// test_sd_block_headers.cpp
//
// SD cards from the field carry data from several devices in ONE TH_Data.bin; each
// data block starts with a 512-byte header that identifies the device. This test locks
// down that header decoding (model, six-digit serial, factory calibration date, block
// first/last time) and the per-header splitting, so a card holding 102 + 212 can no
// longer be parsed as one merged stream labelled "102" (customer complaints R9/R15/R16).
//
// Optional real-card check: set FS_SERVICE_SD_TEST_FILE to a real TH_Data.bin and the
// same test additionally parses it and asserts per-device grouping there.
#include <QtTest>

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QSignalSpy>
#include <QTime>
#include <QVector>
#include <algorithm>

#include "sdblockheader.h"
#include "sdlogextractor.h"
#include "sdmanager.h"

namespace {

QByteArray makeHeader(const QString &model, const QString &serial,
                      const QDate &production, const QDateTime &firstData,
                      const QDateTime &lastData, int sectorCount)
{
    QByteArray header(512, '\0');
    header[0] = 0x01;
    header[1] = char(0xAA);
    header[2] = char(0xBB);
    header[3] = char(0xCC);
    const auto putLe32 = [&](int offset, quint32 value) {
        header[offset] = char(value & 0xFF);
        header[offset + 1] = char((value >> 8) & 0xFF);
        header[offset + 2] = char((value >> 16) & 0xFF);
        header[offset + 3] = char((value >> 24) & 0xFF);
    };
    putLe32(0x04, 64); // body length (unused by the parser test)
    putLe32(0x08, quint32(sectorCount));

    for (int i = 0; i < 10 && i < model.size(); ++i)
        header[0x10 + i] = model.at(i).toLatin1();
    for (int i = 0; i < 6; ++i)
        header[0x10 + 10 + i] = char(serial.at(i).digitValue());

    const auto hexBytes = [](int year) {
        // Reference encoding: two hex digit pairs, e.g. 2025 -> 0x20 0x25.
        QByteArray out;
        out.append(char((year / 100 / 10) * 16 + (year / 100) % 10));
        out.append(char(((year % 100) / 10) * 16 + (year % 100) % 10));
        return out;
    };
    QByteArray prod = hexBytes(production.year());
    prod.append(char((production.month() / 10) * 16 + production.month() % 10));
    prod.append(char((production.day() / 10) * 16 + production.day() % 10));
    for (int i = 0; i < 4; ++i)
        header[0x2C + i] = prod.at(i);

    const auto putTime = [&](int offset, const QDateTime &dt) {
        const QDate base(2015, 1, 1);
        const quint64 days = quint64(base.daysTo(dt.date()));
        const quint64 minutes = quint64(dt.time().hour() * 60 + dt.time().minute());
        const quint64 value = (days << 11) | minutes;
        for (int i = 0; i < 6; ++i)
            header[offset + i] = char((value >> (8 * (5 - i))) & 0xFF);
    };
    putTime(0x70, firstData);
    putTime(0x80, lastData);
    return header;
}

} // namespace

class TestSdBlockHeaders : public QObject
{
    Q_OBJECT

private slots:
    void decodesIdentityAndBlockPeriod();
    void splitByHeaderGroupsRecordsPerDevice();
    void realCardIfProvided();
    void sdManagerSelectsDevicesOnRealCard();
};

void TestSdBlockHeaders::decodesIdentityAndBlockPeriod()
{
    const QDate prod(2026, 5, 10);
    const QDateTime first(QDate(2026, 8, 18), QTime(21, 1));
    const QDateTime last(QDate(2026, 8, 19), QTime(16, 54));
    const QByteArray sec = makeHeader(QStringLiteral("212"), QStringLiteral("000022"),
                                      prod, first, last, 11);

    const SdBlockHeader header = SdBlockHeaderParser::parse(sec, 0);
    QVERIFY(header.isValid());
    QCOMPARE(header.model, QStringLiteral("212"));
    QCOMPARE(header.serial, QStringLiteral("000022"));
    QCOMPARE(header.productionDate, prod);
    QCOMPARE(header.firstData, first);
    QCOMPARE(header.lastData, last);
    QCOMPARE(header.sectorCount, 11);
    QCOMPARE(header.displayLabel(), QStringLiteral("ТМФЦ-212 №000022"));
}

void TestSdBlockHeaders::splitByHeaderGroupsRecordsPerDevice()
{
    const QByteArray sec102 = makeHeader(QStringLiteral("102"), QStringLiteral("000036"),
                                         QDate(2025, 2, 5),
                                         QDateTime(QDate(2025, 2, 5), QTime(10, 0)),
                                         QDateTime(QDate(2025, 2, 5), QTime(12, 0)), 2);
    const QByteArray sec212 = makeHeader(QStringLiteral("212"), QStringLiteral("000022"),
                                         QDate(2026, 5, 10),
                                         QDateTime(QDate(2026, 8, 18), QTime(21, 1)),
                                         QDateTime(QDate(2026, 8, 19), QTime(16, 54)), 11);
    const SdBlockHeader h102 = SdBlockHeaderParser::parse(sec102, 0);
    const SdBlockHeader h212 = SdBlockHeaderParser::parse(sec212, 0);
    QVERIFY(h102.isValid());
    QVERIFY(h212.isValid());

    SdExtractionResult result;
    result.headers = {h102, h212};
    // 4 records: first two belong to 102, last two to 212.
    result.blockStream = QByteArray::fromHex("100000000000100000000001200000000000200000000001");
    result.blockHeaderIndex = {0, 0, 1, 1};

    const QVector<SdDeviceBlock> blocks = SdLogExtractor::splitByHeader(result);
    QCOMPARE(blocks.size(), 2);
    QCOMPARE(blocks.at(0).header.model, QStringLiteral("102"));
    QCOMPARE(blocks.at(0).stream.size(), 12);
    QCOMPARE(blocks.at(1).header.model, QStringLiteral("212"));
    QCOMPARE(blocks.at(1).stream.size(), 12);
}

void TestSdBlockHeaders::realCardIfProvided()
{
    const QString path = qEnvironmentVariable("FS_SERVICE_SD_TEST_FILE");
    if (path.isEmpty() || !QFile::exists(path))
        QSKIP("FS_SERVICE_SD_TEST_FILE not set -- skipping real-card check");

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray data = file.readAll();
    QVERIFY(data.size() > 1024);

    const SdExtractionResult result = SdLogExtractor::extract(data);
    QVERIFY2(result.headers.size() >= 2, "expected at least two device block headers");

    QStringList models;
    for (const SdBlockHeader &header : result.headers)
        models << header.model;
    QVERIFY2(models.contains(QStringLiteral("102")), qPrintable(models.join(',')));
    QVERIFY2(models.contains(QStringLiteral("212")), qPrintable(models.join(',')));

    const QVector<SdDeviceBlock> blocks = SdLogExtractor::splitByHeader(result);
    QCOMPARE(blocks.size(), result.headers.size());
    for (const SdDeviceBlock &block : blocks)
        QVERIFY2(!block.stream.isEmpty(), qPrintable(block.header.displayLabel()));

    qInfo() << "real card blocks:" << blocks.size();
    for (const SdDeviceBlock &block : blocks) {
        qInfo() << " " << block.header.displayLabel() << "sector" << block.header.sector
                << "records" << block.stream.size() / 6
                << "period" << block.header.firstData << "-" << block.header.lastData;
    }
}

void TestSdBlockHeaders::sdManagerSelectsDevicesOnRealCard()
{
    const QString path = qEnvironmentVariable("FS_SERVICE_SD_TEST_FILE");
    if (path.isEmpty() || !QFile::exists(path))
        QSKIP("FS_SERVICE_SD_TEST_FILE not set -- skipping real SDManager check");

    SDManager manager;
    QSignalSpy readySpy(&manager, &SDManager::logDataReady);
    QSignalSpy errorSpy(&manager, &SDManager::error);
    ProcessedLogBatch captured;
    QObject::connect(&manager, &SDManager::logDataReady,
                     [&captured](const ProcessedLogBatch &batch) { captured = batch; });

    manager.readFile(path, QStringLiteral("102"));
    QVERIFY2(readySpy.wait(10000) || !errorSpy.isEmpty(), qPrintable(
        errorSpy.isEmpty() ? QStringLiteral("timed out waiting for SD parse")
                           : errorSpy.first().first().toString()));

    // The real card used for verification holds 8x 102 №000036 and 3x 212 №000022.
    QCOMPARE(manager.detectedDevices().size(), 2);
    QVERIFY(manager.detectedDevices().at(0).contains(QStringLiteral("102")));
    QVERIFY(manager.detectedDevices().at(1).contains(QStringLiteral("212")));

    // Default selection = the device with the newest data (212 on this card).
    QCOMPARE(manager.selectedDeviceModel(), QStringLiteral("212"));
    QCOMPARE(manager.selectedDeviceSerial(), QStringLiteral("000022"));
    // Factory date 10.05.2026 + 2 years, exactly like the reference tool.
    QCOMPARE(manager.selectedDeviceNextCalibrationDate(), QStringLiteral("10.05.2028"));

    // Reports must not be labelled 102 for this device any more.
    QCOMPARE(manager.lastModelType(), QStringLiteral("212"));

    // Zero-dip diagnostic (customer R15): a merged 102+212 stream used to sprinkle
    // zeros into the 212 chart. Log the selected 212 batch's value envelope and count
    // records where both internal values are exactly zero.
    int zeroPairs = 0;
    float minTemp = 1e9f, maxTemp = -1e9f, minHum = 1e9f, maxHum = -1e9f;
    for (const Data::LogPoint &point : captured) {
        if (point.tempCIn == 0.0f && point.humidityIn == 0.0f)
            ++zeroPairs;
        minTemp = std::min(minTemp, point.tempCIn);
        maxTemp = std::max(maxTemp, point.tempCIn);
        minHum = std::min(minHum, point.humidityIn);
        maxHum = std::max(maxHum, point.humidityIn);
    }
    qInfo() << "selected 212 batch:" << captured.size() << "points;"
            << "T" << minTemp << ".." << maxTemp << "Rh" << minHum << ".." << maxHum
            << "zeroPairs" << zeroPairs;
    qInfo() << "212 SD control ranges:"
            << "Tin" << manager.hasControlRange(Sensors::TemperatureIn)
            << manager.controlRangeLower(Sensors::TemperatureIn)
            << manager.controlRangeUpper(Sensors::TemperatureIn)
            << "RhIn" << manager.hasControlRange(Sensors::HumidityIn)
            << manager.controlRangeLower(Sensors::HumidityIn)
            << manager.controlRangeUpper(Sensors::HumidityIn);

    // Selecting the 102 device switches model/serial and re-slices its sessions.
    manager.selectDevice(0);
    QCOMPARE(manager.selectedDeviceModel(), QStringLiteral("102"));
    QCOMPARE(manager.selectedDeviceSerial(), QStringLiteral("000036"));
    QVERIFY(!manager.detectedSessions().isEmpty());
}

QTEST_GUILESS_MAIN(TestSdBlockHeaders)
#include "test_sd_block_headers.moc"
