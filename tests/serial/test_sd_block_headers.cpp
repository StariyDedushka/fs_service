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

#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTime>
#include <QVector>
#include <algorithm>
#include <map>
#include <utility>

#include "exporttable212.h"
#include "logrepository.h"
#include "sdblockheader.h"
#include "sdlogextractor.h"
#include "sdmanager.h"
#include "xlsxdocument.h"

#ifndef FS_SERVICE_TEST_DATA_DIR
#define FS_SERVICE_TEST_DATA_DIR "tests/data"
#endif

namespace {

// Mandatory real-card sample: tests/data/sd/TH_Data.bin. An explicit env var can
// point at a fresh card dump, but the committed sample is the default and the test
// FAILS (not skips) when it is missing.
QString sdSamplePath()
{
    const QString override = qEnvironmentVariable("FS_SERVICE_SD_TEST_FILE");
    return override.isEmpty()
               ? QStringLiteral(FS_SERVICE_TEST_DATA_DIR) + QStringLiteral("/sd/TH_Data.bin")
               : override;
}

QByteArray sha256Hex(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

} // namespace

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

namespace {

// Minimal provider so the real SD session can go through the same exporters the app
// uses, without a GUI. Data comes from LogRepository::getReportLogData(), exactly as
// ExportDataAggregator supplies it.
class SdReportProvider : public IExportDataProvider
{
public:
    QVector<Data::LogPoint> data;
    QString sn;
    QString model;
    QString start;
    QString end;
    bool external = false;
    std::map<Sensors::ReadingType, std::pair<double, double>> ranges;

    QVector<Data::LogPoint> getLogData() const override { return data; }
    QString getSn() const override { return sn; }
    QString getModelDevice() const override { return model; }
    QString getCompany() const override { return QStringLiteral("Тест"); }
    QString getLocation() const override { return QStringLiteral("Тест"); }
    QString getResponsible() const override { return QStringLiteral("Тест"); }
    QString getNextCalibrationDate() const override { return QString(); }
    bool getIsExternalSensor() const override { return external; }
    QString getLogStartTimeString() const override { return start; }
    QString getLogEndTimeString() const override { return end; }
    QString getLogDurationString() const override { return QString(); }
    double getControlRangeLower(Sensors::ReadingType type) const override
    {
        const auto it = ranges.find(type);
        return it == ranges.end() ? 0.0 : it->second.first;
    }
    double getControlRangeUpper(Sensors::ReadingType type) const override
    {
        const auto it = ranges.find(type);
        return it == ranges.end() ? 0.0 : it->second.second;
    }
    double getMaxTemperature(bool) const override { return 0; }
    double getMinTemperature(bool) const override { return 0; }
    double getAverageTemperature(bool) const override { return 0; }
    double getMedianTemperature(bool) const override { return 0; }
    double getMaxHumidity(bool) const override { return 0; }
    double getMinHumidity(bool) const override { return 0; }
    double getAverageHumidity(bool) const override { return 0; }
    double getAverageWeightedHumidity(bool) const override { return 0; }
    QString getNormTimeString() const override { return QString(); }
    QString getOvercoolingTimeString() const override { return QString(); }
    QString getOverheatingTimeString() const override { return QString(); }
    QString getViolationTimeString() const override { return QString(); }
    QString getUnderHumidTimeString() const override { return QString(); }
    QString getOverHumidTimeString() const override { return QString(); }
    bool getIsCriticalViolation() const override { return false; }
    int getTimezone() const override { return 0; }
    int getMeasureInterval() const override { return 1; }
    int getStartDelay() const override { return 0; }
    QVector<Data::Inspection> getInspectionDateTimes() const override { return {}; }
};

} // namespace

class TestSdBlockHeaders : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void decodesIdentityAndBlockPeriod();
    void splitByHeaderGroupsRecordsPerDevice();
    void realCardIfProvided();
    void sdManagerSelectsDevicesOnRealCard();
};

void TestSdBlockHeaders::initTestCase()
{
    qputenv("FS_SERVICE_DISABLE_REPORT_OPEN", "1");
}void TestSdBlockHeaders::decodesIdentityAndBlockPeriod()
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
    const QString path = sdSamplePath();
    QVERIFY2(QFile::exists(path), qPrintable(path));

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray data = file.readAll();
    QVERIFY(data.size() > 1024);

    // Integrity of the committed sample (expected.json next to TH_Data.bin).
    const QString manifestPath = QFileInfo(path).dir().filePath(QStringLiteral("expected.json"));
    QVERIFY2(QFile::exists(manifestPath), qPrintable(manifestPath));
    QFile manifest(manifestPath);
    QVERIFY(manifest.open(QIODevice::ReadOnly));
    const QJsonObject expected = QJsonDocument::fromJson(manifest.readAll()).object();
    QCOMPARE(sha256Hex(data), expected.value("sha256").toString().toLatin1());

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
    const QString path = sdSamplePath();
    QVERIFY2(QFile::exists(path), qPrintable(path));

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

    // 16.08 session on the verification card: session #1 of the 212 device (after
    // 18.05 and before 18.08). Dump it so the report's values can be compared against
    // the raw SD block and the app's own parse.
    manager.selectDevice(1);
    if (manager.detectedSessions().size() > 1) {
        manager.selectSession(1);
        qInfo() << "16.08 session batch:" << captured.size() << "points";
        for (int i = 0; i < captured.size() && i < 20; ++i) {
            qInfo() << "  " << QDateTime::fromSecsSinceEpoch(static_cast<qint64>(captured.at(i).timestamp))
                               .toString("dd.MM.yyyy hh:mm")
                    << "T=" << captured.at(i).tempCIn << "Rh=" << captured.at(i).humidityIn;
        }
    }

    // --- End-to-end: the selected 16.08 SD session must reach the report at FULL
    // resolution and with the raw values. The old decompressor dropped the first
    // point and shifted every value by one interval, so this used to be 11 rows
    // ending 15:53 with values 26.0..24.9; the raw block has 12 points 15:43..15:54.
    {
        LogRepository repository;
        repository.setLogData(captured,
                              static_cast<int>(manager.controlRangeLower(Sensors::TemperatureIn)),
                              static_cast<int>(manager.controlRangeUpper(Sensors::TemperatureIn)),
                              static_cast<int>(manager.controlRangeLower(Sensors::HumidityIn)),
                              static_cast<int>(manager.controlRangeUpper(Sensors::HumidityIn)));

        const QVector<Data::LogPoint> reportData = repository.getReportLogData();
        QCOMPARE(reportData.size(), 12);
        QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.first().timestamp))
                     .toString("dd.MM.yyyy hh:mm"),
                 QStringLiteral("16.08.2026 15:43"));
        QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.last().timestamp))
                     .toString("dd.MM.yyyy hh:mm"),
                 QStringLiteral("16.08.2026 15:54"));
        QCOMPARE(reportData.first().tempCIn, 26.1f);
        QCOMPARE(reportData.last().tempCIn, 24.9f);

        SdReportProvider provider;
        provider.data = reportData;
        provider.sn = manager.selectedDeviceSerial();
        provider.model = manager.selectedDeviceModel();
        provider.start = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.first().timestamp))
                             .toString("dd.MM.yyyy hh:mm:ss");
        provider.end = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.last().timestamp))
                           .toString("dd.MM.yyyy hh:mm:ss");
        provider.ranges = {
            {Sensors::TemperatureIn, {manager.controlRangeLower(Sensors::TemperatureIn),
                                      manager.controlRangeUpper(Sensors::TemperatureIn)}},
            {Sensors::HumidityIn, {manager.controlRangeLower(Sensors::HumidityIn),
                                   manager.controlRangeUpper(Sensors::HumidityIn)}},
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("sd_16_08.xlsx");
        ExportTable212 table(&provider);
        table.setOutputPath(path);
        table.generateTable();
        QVERIFY(QFile::exists(path));

        QXlsx::Document doc(path);
        QCOMPARE(doc.read(7, 1).toString(), QStringLiteral("16.08.26 15:43"));
        QCOMPARE(doc.read(7, 2).toString(), QStringLiteral("26.1"));
        QCOMPARE(doc.read(18, 1).toString(), QStringLiteral("16.08.26 15:54"));
        QCOMPARE(doc.read(18, 2).toString(), QStringLiteral("24.9"));
        QCOMPARE(doc.read(18, 4).toString(), QStringLiteral("Нет")); // inside 15..30 / 30..65
    }

    // Selecting the 102 device switches model/serial and re-slices its sessions.
    manager.selectDevice(0);
    QCOMPARE(manager.selectedDeviceModel(), QStringLiteral("102"));
    QCOMPARE(manager.selectedDeviceSerial(), QStringLiteral("000036"));
    QVERIFY(!manager.detectedSessions().isEmpty());
}

QTEST_GUILESS_MAIN(TestSdBlockHeaders)
#include "test_sd_block_headers.moc"
