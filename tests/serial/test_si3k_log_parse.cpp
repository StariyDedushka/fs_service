// test_si3k_log_parse.cpp
//
// REAL-DEVICE REGRESSION (mandatory on every build/deploy).
//
// Sample: tests/data/si3k/001919_2026-11-13/ — a real 316-byte SI-3K log captured
// from COM3 on 13.11.2026 plus the 8 EEPROM log-timestamp bytes. The payload contains
// 0x3B (';') inside its temperature records, which used to truncate parsing to 21
// records / 42 minutes and decode a fake "26.09.2016" date.
//
// The test drives the real parser and LogRepository over the committed bytes, then
// generates the SI-3K xlsx report from that data and checks its rows.
#include <QtTest>

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QVector>

#include "exporttablesi3k.h"
#include "logrepository.h"
#include "protocolsi3k.h"
#include "xlsxdocument.h"

#ifndef FS_SERVICE_TEST_DATA_DIR
#define FS_SERVICE_TEST_DATA_DIR "tests/data"
#endif

namespace {

const QByteArray kTimestampBytes = QByteArray::fromHex("356dbcc1356dbd4c");

QString sampleDir()
{
    const QString override = qEnvironmentVariable("FS_SERVICE_SI3K_SAMPLE_DIR");
    return override.isEmpty()
               ? QStringLiteral(FS_SERVICE_TEST_DATA_DIR) + QStringLiteral("/si3k/001919_2026-11-13")
               : override;
}

QByteArray sha256Hex(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

QByteArray makeRecord(int amount, int tempDeci)
{
    const quint16 raw = quint16((amount & 0xF) << 12) | quint16(tempDeci & 0x7FF);
    QByteArray record;
    record.append(char((raw >> 8) & 0xFF));
    record.append(char(raw & 0xFF));
    return record;
}

class SampleProvider : public IExportDataProvider
{
public:
    QVector<Data::LogPoint> data;
    QString sn = QStringLiteral("001919");
    QString model = QStringLiteral("si3k");
    QString start;
    QString end;

    QVector<Data::LogPoint> getLogData() const override { return data; }
    QString getSn() const override { return sn; }
    QString getModelDevice() const override { return model; }
    QString getCompany() const override { return QStringLiteral("Реальный сэмпл"); }
    QString getLocation() const override { return QStringLiteral("Палатка"); }
    QString getResponsible() const override { return QString(); }
    QString getNextCalibrationDate() const override { return QString(); }
    bool getIsExternalSensor() const override { return false; }
    QString getLogStartTimeString() const override { return start; }
    QString getLogEndTimeString() const override { return end; }
    QString getLogDurationString() const override { return QString(); }

    double getControlRangeLower(Sensors::ReadingType type) const override
    {
        return type == Sensors::TemperatureIn ? 2.0 : 0.0;
    }
    double getControlRangeUpper(Sensors::ReadingType type) const override
    {
        return type == Sensors::TemperatureIn ? 25.0 : 0.0;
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
    qint64 getViolationMinutes() const override { return 0; }
    int getTimezone() const override { return 3; }
    int getMeasureInterval() const override { return 2; }
    int getStartDelay() const override { return 0; }
    QVector<Data::Inspection> getInspectionDateTimes() const override { return {}; }
};

} // namespace

class TestSi3kLogParse : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void separatorInsideBinaryPayloadDoesNotTruncate();
    void timestampsAdvanceByAmount();
    void violationCountersUseSixRanges();
    void realDeviceSample();
};

void TestSi3kLogParse::initTestCase()
{
    qputenv("FS_SERVICE_DISABLE_REPORT_OPEN", "1");
}

void TestSi3kLogParse::separatorInsideBinaryPayloadDoesNotTruncate()
{
    QByteArray logs = makeRecord(2, 0x0FA) + makeRecord(2, 0x13B) + makeRecord(2, 0x0F0);
    QVERIFY(logs.contains(';'));

    ProtocolSi3k protocol;
    const QVector<Data::LogPoint> points = protocol.parseLogs(logs + ';' + kTimestampBytes, 2);
    QCOMPARE(points.size(), 3); // indexOf(';') produced 1
    QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(points.first().timestamp)),
             QDateTime(QDate(2026, 11, 13), QTime(1, 38)));
}

void TestSi3kLogParse::timestampsAdvanceByAmount()
{
    QByteArray raw = makeRecord(2, 0x0FA) + makeRecord(2, 0x0FA) + makeRecord(2, 0x0FA)
                     + ';' + kTimestampBytes;

    ProtocolSi3k protocol;
    const QVector<Data::LogPoint> points = protocol.parseLogs(raw, 2);
    QCOMPARE(points.size(), 3);
    const qint64 start = QDateTime(QDate(2026, 11, 13), QTime(1, 38)).toSecsSinceEpoch();
    QCOMPARE(static_cast<qint64>(points.at(0).timestamp), start);
    QCOMPARE(static_cast<qint64>(points.at(1).timestamp), start + 4 * 60);
    QCOMPARE(static_cast<qint64>(points.at(2).timestamp), start + 8 * 60);
}

void TestSi3kLogParse::violationCountersUseSixRanges()
{
    // Real raw counter bytes from the 13.11.2026 device (logged during the live
    // read). Six ranges x 2 bytes; using getRangeTableCount()=15 here both rejected
    // the read as "insufficient data" and would have overflowed violations[6].
    const QByteArray violation = QByteArray::fromHex("000000000292029202700000");
    const QByteArray totals    = QByteArray::fromHex("000000000000002202700000");

    ProtocolSi3k protocol;
    const QVector<TableViolations::ViolationCounters> counters =
        protocol.parseViolationCounters(violation, totals);
    QCOMPARE(counters.size(), 16);

    // Model rows are header/boundary + data; data rows are 2,4,8,10,12,14.
    QCOMPARE(counters.at(2).violationMinutes, 0);
    QCOMPARE(counters.at(4).violationMinutes, 0);
    QCOMPARE(counters.at(8).violationMinutes, 658);
    QCOMPARE(counters.at(10).violationMinutes, 658);
    QCOMPARE(counters.at(12).violationMinutes, 624);
    QCOMPARE(counters.at(14).violationMinutes, 0);
    QCOMPARE(counters.at(10).totalMinutes, 34);
    QCOMPARE(counters.at(12).totalMinutes, 624);
}

void TestSi3kLogParse::realDeviceSample()
{
    const QString dir = sampleDir();
    const QString logPath = dir + QStringLiteral("/log.bin");
    const QString tsPath = dir + QStringLiteral("/timestamp.bin");
    const QString expectedPath = dir + QStringLiteral("/expected.json");
    QVERIFY2(QFile::exists(logPath), qPrintable(logPath));
    QVERIFY2(QFile::exists(tsPath), qPrintable(tsPath));
    QVERIFY2(QFile::exists(expectedPath), qPrintable(expectedPath));

    QFile logFile(logPath);
    QFile tsFile(tsPath);
    QFile expectedFile(expectedPath);
    QVERIFY(logFile.open(QIODevice::ReadOnly));
    QVERIFY(tsFile.open(QIODevice::ReadOnly));
    QVERIFY(expectedFile.open(QIODevice::ReadOnly));
    const QByteArray logs = logFile.readAll();
    const QByteArray ts = tsFile.readAll();
    const QJsonObject expected = QJsonDocument::fromJson(expectedFile.readAll()).object();

    QCOMPARE(sha256Hex(logs), expected.value("log_sha256").toString().toLatin1());
    QCOMPARE(sha256Hex(ts), expected.value("timestamp_sha256").toString().toLatin1());
    QCOMPARE(logs.size(), expected.value("log_bytes").toInt());
    QCOMPARE(ts.size(), expected.value("timestamp_bytes").toInt());

    ProtocolSi3k protocol;
    const auto [start, end] = protocol.parseLogStartEndTime(ts);
    QCOMPARE(start.toString("yyyy-MM-ddTHH:mm:ss"), expected.value("device_start").toString());
    QCOMPARE(end.toString("yyyy-MM-ddTHH:mm:ss"), expected.value("device_end").toString());

    const QVector<Data::LogPoint> points = protocol.parseLogs(logs + ';' + ts, 2);
    QCOMPARE(points.size(), expected.value("records").toInt());

    LogRepository repository;
    repository.setMeasureInterval(2);
    repository.setLogData(points, 2, 25, 0, 0);
    const QVector<Data::LogPoint> reportData = repository.getReportLogData();

    QCOMPARE(reportData.size(), expected.value("points").toInt());
    QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.first().timestamp))
                 .toString("yyyy-MM-ddTHH:mm:ss"),
             expected.value("report_start").toString());
    QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.last().timestamp))
                 .toString("yyyy-MM-ddTHH:mm:ss"),
             expected.value("report_end").toString());

    double minTemp = reportData.first().tempCIn;
    double maxTemp = minTemp;
    for (const auto &point : reportData) {
        minTemp = std::min(minTemp, static_cast<double>(point.tempCIn));
        maxTemp = std::max(maxTemp, static_cast<double>(point.tempCIn));
    }
    QVERIFY2(qAbs(minTemp - expected.value("temp_min").toDouble()) < 0.05,
             qPrintable(QString::number(minTemp)));
    QVERIFY2(qAbs(maxTemp - expected.value("temp_max").toDouble()) < 0.05,
             qPrintable(QString::number(maxTemp)));
    QCOMPARE(repository.getViolationMinutes(), qint64(expected.value("raw_minutes_outside_norm").toInt()));

    // Real data -> real xlsx report (the same exporter the application uses).
    SampleProvider provider;
    provider.data = reportData;
    provider.start = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.first().timestamp))
                         .toString("dd.MM.yyyy hh:mm:ss");
    provider.end = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.last().timestamp))
                       .toString("dd.MM.yyyy hh:mm:ss");

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString xlsxPath = tempDir.filePath("si3k_real.xlsx");
    ExportTableSi3k table(&provider);
    table.setOutputPath(xlsxPath);
    table.generateTable();
    QVERIFY(QFile::exists(xlsxPath));

    QXlsx::Document doc(xlsxPath);
    int rows = 0;
    for (int row = 6; row < 1000; ++row) {
        // Stop at the first row that is not a measurement (header/footer rows have
        // an empty temperature cell).
        if (doc.read(row, 1).toString().isEmpty() || doc.read(row, 2).toString().isEmpty())
            break;
        ++rows;
    }
    QCOMPARE(rows, expected.value("report_rows").toInt());
    QVERIFY(doc.read(3, 2).toString().contains(QStringLiteral("13.11.2026")));
    QCOMPARE(doc.read(6, 1).toString(), QStringLiteral("13.11.26 01:38"));
    QCOMPARE(doc.read(6 + rows - 1, 1).toString(), QStringLiteral("13.11.26 12:40"));
}

QTEST_GUILESS_MAIN(TestSi3kLogParse)
#include "test_si3k_log_parse.moc"
