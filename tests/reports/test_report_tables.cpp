// test_report_tables.cpp
//
// End-to-end checks for the xlsx table reports the customer complained about:
//  - 102 must actually contain the humidity column and its values (R3);
//  - 212 must label the sensor correctly and print "-" for a disabled control
//    range instead of the -110 sentinel (R13);
//  - report file names must carry the 212 sensor suffix (_in/_out) so internal and
//    external reports cannot overwrite each other (R14).
//
// Generation runs headless: FS_SERVICE_DISABLE_REPORT_OPEN keeps the exporters from
// launching Excel/system PDF viewers during the test.
#include <QtTest>

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QMap>
#include <QTemporaryDir>
#include <QTime>
#include <QVariant>
#include <map>
#include <utility>

#include "exporttable102.h"
#include "exporttable212.h"
#include "reportnaming.h"
#include "xlsxdocument.h"

namespace {
Data::LogPoint makePoint(const QDate &date, const QTime &time,
                         float tempIn, float humidIn, float tempOut, float humidOut)
{
    Data::LogPoint point;
    point.timestamp = static_cast<quint64>(QDateTime(date, time).toSecsSinceEpoch());
    point.tempCIn = tempIn;
    point.humidityIn = humidIn;
    point.tempCOut = tempOut;
    point.humidityOut = humidOut;
    return point;
}

class FakeProvider : public IExportDataProvider
{
public:
    QVector<Data::LogPoint> data;
    QString sn = QStringLiteral("000054");
    QString model = QStringLiteral("102");
    bool external = false;
    std::map<Sensors::ReadingType, std::pair<double, double>> ranges;

    QVector<Data::LogPoint> getLogData() const override { return data; }
    QString getSn() const override { return sn; }
    QString getModelDevice() const override { return model; }
    QString getCompany() const override { return QStringLiteral("ООО Тест"); }
    QString getLocation() const override { return QStringLiteral("Склад"); }
    QString getResponsible() const override { return QStringLiteral("Иванов"); }
    QString getNextCalibrationDate() const override { return QString(); }
    bool getIsExternalSensor() const override { return external; }

    QString getLogStartTimeString() const override { return QStringLiteral("29.09.2026 12:43:00"); }
    QString getLogEndTimeString() const override { return QStringLiteral("29.09.2026 14:55:00"); }
    QString getLogDurationString() const override { return QStringLiteral("2 ч 12 мин"); }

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

    double getMaxTemperature(bool) const override { return 30.9; }
    double getMinTemperature(bool) const override { return 30.9; }
    double getAverageTemperature(bool) const override { return 30.9; }
    double getMedianTemperature(bool) const override { return 30.9; }
    double getMaxHumidity(bool) const override { return 45.5; }
    double getMinHumidity(bool) const override { return 45.5; }
    double getAverageHumidity(bool) const override { return 45.5; }
    double getAverageWeightedHumidity(bool) const override { return 45.5; }

    QString getNormTimeString() const override { return QStringLiteral("0"); }
    QString getOvercoolingTimeString() const override { return QStringLiteral("0"); }
    QString getOverheatingTimeString() const override { return QStringLiteral("0"); }
    QString getViolationTimeString() const override { return QStringLiteral("0"); }
    QString getUnderHumidTimeString() const override { return QStringLiteral("0"); }
    QString getOverHumidTimeString() const override { return QStringLiteral("0"); }
    bool getIsCriticalViolation() const override { return false; }

    int getTimezone() const override { return 0; }
    int getMeasureInterval() const override { return 1; }
    int getStartDelay() const override { return 15; }

    QVector<Data::Inspection> getInspectionDateTimes() const override { return {}; }
};
} // namespace

class TestReportTables : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void exportTable102ContainsHumidityColumn();
    void exportTable212PrintsDashForDisabledExternalRange();
    void exportTable212MarksHumidityViolation();
    void reportFileNamesCarry212SensorSuffix();
};

void TestReportTables::initTestCase()
{
    // Keep the exporters from spawning Excel/LibreOffice while running headless.
    qputenv("FS_SERVICE_DISABLE_REPORT_OPEN", "1");
}

void TestReportTables::exportTable102ContainsHumidityColumn()
{
    FakeProvider provider;
    provider.model = QStringLiteral("102");
    provider.sn = QStringLiteral("000054");
    provider.data = {makePoint(QDate(2026, 9, 29), QTime(12, 43), 30.9f, 45.5f, 0.0f, 0.0f)};
    provider.ranges = {
        {Sensors::TemperatureIn, {8.0, 15.0}},
        {Sensors::HumidityIn, {30.0, 50.0}},
    };

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("table102.xlsx");

    ExportTable102 table(&provider);
    table.setOutputPath(path);
    table.generateTable();
    QVERIFY(QFile::exists(path));

    QXlsx::Document doc(path);
    QCOMPARE(doc.read(1, 1).toString(), QStringLiteral("ТАБЛИЦА ТЕМПЕРАТУРЫ И ВЛАЖНОСТИ ГИГРОМЕТРА"));
    QCOMPARE(doc.read(4, 3).toString(), QStringLiteral("Rh, %"));
    QCOMPARE(doc.read(6, 3).toString(), QStringLiteral("45.5"));
    QVERIFY(doc.read(5, 2).toString().contains(QStringLiteral("8")));
    QVERIFY(doc.read(5, 2).toString().contains(QStringLiteral("30")));
    QCOMPARE(doc.read(6, 5).toString(), QStringLiteral("Да"));
}

void TestReportTables::exportTable212PrintsDashForDisabledExternalRange()
{
    FakeProvider provider;
    provider.model = QStringLiteral("212");
    provider.sn = QStringLiteral("000055");
    provider.external = true;
    provider.data = {makePoint(QDate(2026, 9, 29), QTime(12, 43), 0.0f, 0.0f, 30.4f, 27.9f)};
    // Disabled external control: the device's own -110 sentinel on both channels.
    provider.ranges = {
        {Sensors::TemperatureOut, {-110.0, -110.0}},
        {Sensors::HumidityOut, {-110.0, -110.0}},
    };

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("table212.xlsx");

    ExportTable212 table(&provider);
    table.setOutputPath(path);
    table.generateTable();
    QVERIFY(QFile::exists(path));

    QXlsx::Document doc(path);
    QCOMPARE(doc.read(4, 2).toString(), QStringLiteral("Внешний"));
    QCOMPARE(doc.read(5, 3).toString(), QStringLiteral("Влажность, %"));
    QCOMPARE(doc.read(6, 2).toString(), QStringLiteral("-"));
    QCOMPARE(doc.read(6, 3).toString(), QStringLiteral("-"));
    QCOMPARE(doc.read(7, 2).toString(), QStringLiteral("30.4"));
    QCOMPARE(doc.read(7, 3).toString(), QStringLiteral("27.9"));
}

void TestReportTables::exportTable212MarksHumidityViolation()
{
    // Customer R15: Rh 25..45 % against a 65..80 % range must be flagged "Да" even
    // when the temperature is inside its range. The old column only checked
    // tooHot/tooCold, so this report said "Нет" on every row.
    FakeProvider provider;
    provider.model = QStringLiteral("212");
    provider.sn = QStringLiteral("000022");
    provider.data = {
        makePoint(QDate(2026, 11, 6), QTime(14, 40), 21.7f, 30.1f, 0.0f, 0.0f),
        makePoint(QDate(2026, 11, 6), QTime(14, 41), 21.0f, 70.0f, 0.0f, 0.0f),
    };
    provider.ranges = {
        {Sensors::TemperatureIn, {15.0, 30.0}},
        {Sensors::HumidityIn, {65.0, 80.0}},
    };

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("table212_humidity.xlsx");

    ExportTable212 table(&provider);
    table.setOutputPath(path);
    table.generateTable();
    QVERIFY(QFile::exists(path));

    QXlsx::Document doc(path);
    QCOMPARE(doc.read(6, 3).toString(), QStringLiteral("с 65 до 80 %"));
    QCOMPARE(doc.read(7, 4).toString(), QStringLiteral("Да"));  // Rh 30.1 < 65
    QCOMPARE(doc.read(8, 4).toString(), QStringLiteral("Нет")); // Rh 70 inside
    QCOMPARE(doc.read(7, 5).toString(), QStringLiteral("Да"));
}

void TestReportTables::reportFileNamesCarry212SensorSuffix()
{
    QCOMPARE(ReportNaming::buildFileName(QStringLiteral("ТМФЦ-212"), QStringLiteral("000055"),
                                         QStringLiteral("29.09.2026"), QStringLiteral("29.09.2026"),
                                         QStringLiteral("pdf"), QStringLiteral("_out")),
             QStringLiteral("ТМФЦ-212_000055_29.09.2026_29.09.2026_out.pdf"));
    QCOMPARE(ReportNaming::buildFileName(QStringLiteral("ТМФЦ-212"), QStringLiteral("000055"),
                                         QStringLiteral("29.09.2026"), QStringLiteral("29.09.2026"),
                                         QStringLiteral("xlsx"), QStringLiteral("_in")),
             QStringLiteral("ТМФЦ-212_000055_29.09.2026_29.09.2026_in.xlsx"));
    // 102 has a single sensor: no suffix, name unchanged from before this round.
    QCOMPARE(ReportNaming::buildFileName(QStringLiteral("ТМФЦ-102"), QStringLiteral("000054"),
                                         QStringLiteral("29.09.2026"), QStringLiteral("29.09.2026"),
                                         QStringLiteral("pdf")),
             QStringLiteral("ТМФЦ-102_000054_29.09.2026_29.09.2026.pdf"));
}

QTEST_GUILESS_MAIN(TestReportTables)
#include "test_report_tables.moc"
