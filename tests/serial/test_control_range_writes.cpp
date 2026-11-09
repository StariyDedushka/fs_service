// test_control_range_writes.cpp
//
// Regression tests for the control-range *write* encoding, the part that could not
// be verified on real hardware in this environment. They lock down the two defects
// behind the customer's "Записать настройки не срабатывают" complaint (R7/R8/R11):
//
//  - 212 EEPROM offsets must be chosen per sensor, not by std::map iteration order
//    (a disabled/missing channel used to shift every following channel onto the
//    wrong address);
//  - 102's flags byte also carries a humidity nibble, so humidity control is
//    writable at all (hasControlRange() used to reject it, silently dropping the
//    humidity range from every write).
#include <QtTest>

#include <QByteArray>
#include <QVector>
#include <map>
#include <utility>

#include "protocol102.h"
#include "protocol212.h"

namespace {
struct Frame
{
    int command;
    int data1;
    int data2;
};

// Every protocol command is a 7-byte frame: F0 EA E5 <cmd> <data1> <data2> <checksum>.
QVector<Frame> splitFrames(const QByteArray &bytes)
{
    QVector<Frame> frames;
    for (int i = 0; i + 6 < bytes.size(); i += 7) {
        frames.append({static_cast<quint8>(bytes.at(i + 3)),
                       static_cast<quint8>(bytes.at(i + 4)),
                       static_cast<quint8>(bytes.at(i + 5))});
    }
    return frames;
}

using Ranges = std::map<Sensors::ReadingType, std::pair<int, int>>;
} // namespace

class TestControlRangeWrites : public QObject
{
    Q_OBJECT

private slots:
    void protocol212AllFourChannelsUseFixedSensorOffsets();
    void protocol212MissingChannelsDoNotShiftOffsets();
    void protocol212DisabledChannelWritesMinus110Sentinel();
    void protocol102SupportsHumidityControl();
    void protocol102FlagsEncodeTemperatureAndHumidityNibbles();
    void protocol102AllChannelsDisabledWritesZeroFlags();
};

void TestControlRangeWrites::protocol212AllFourChannelsUseFixedSensorOffsets()
{
    Protocol212 protocol;
    const Ranges ranges{
        {Sensors::TemperatureIn, {5, 55}},
        {Sensors::TemperatureOut, {-30, 50}},
        {Sensors::HumidityIn, {15, 60}},
        {Sensors::HumidityOut, {10, 90}},
    };

    const QVector<Frame> frames = splitFrames(protocol.buildWriteControlSettingsCommand(ranges));

    // 8 EEPROM byte writes (two per channel) + one "save settings" frame.
    QCOMPARE(frames.size(), 9);
    const QVector<std::pair<int, int>> expected{
        {0x44, 5}, {0x45, 55},        // internal temperature (signed byte)
        {0x46, 0xE2}, {0x47, 50},     // external temperature, -30 as int8
        {0x48, 15}, {0x49, 60},       // internal humidity
        {0x4A, 10}, {0x4B, 90},       // external humidity
    };
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(frames.at(i).data2, expected.at(i).first);   // EEPROM address
        QCOMPARE(frames.at(i).data1, expected.at(i).second);  // byte value
    }
}

void TestControlRangeWrites::protocol212MissingChannelsDoNotShiftOffsets()
{
    // The exact regression: only internal channels present. Humidity must still land
    // at 0x48/0x49; the old shift++ loop would have put it at 0x46/0x47 (external
    // temperature's slot) because TemperatureOut was absent from the map.
    Protocol212 protocol;
    const Ranges ranges{
        {Sensors::TemperatureIn, {5, 55}},
        {Sensors::HumidityIn, {15, 60}},
    };

    const QVector<Frame> frames = splitFrames(protocol.buildWriteControlSettingsCommand(ranges));

    QCOMPARE(frames.size(), 5); // 4 writes + save
    QCOMPARE(frames.at(0).data2, 0x44);
    QCOMPARE(frames.at(1).data2, 0x45);
    QCOMPARE(frames.at(2).data2, 0x48);
    QCOMPARE(frames.at(3).data2, 0x49);
}

void TestControlRangeWrites::protocol212DisabledChannelWritesMinus110Sentinel()
{
    // "Контроль выключен" on 212 is the device's own -110 value (reference tool
    // FSTool's kNotControlledValue), not a skipped write or a zero range.
    Protocol212 protocol;
    const Ranges ranges{
        {Sensors::TemperatureOut, {-110, -110}},
    };

    const QVector<Frame> frames = splitFrames(protocol.buildWriteControlSettingsCommand(ranges));

    QCOMPARE(frames.size(), 3); // 2 writes + save
    QCOMPARE(frames.at(0).data2, 0x46);
    QCOMPARE(frames.at(0).data1, 0x92); // -110 as int8
    QCOMPARE(frames.at(1).data2, 0x47);
    QCOMPARE(frames.at(1).data1, 0x92);
}

void TestControlRangeWrites::protocol102SupportsHumidityControl()
{
    Protocol102 protocol;
    QVERIFY(protocol.hasControlRange(Sensors::TemperatureIn));
    QVERIFY(protocol.hasControlRange(Sensors::HumidityIn));
}

void TestControlRangeWrites::protocol102FlagsEncodeTemperatureAndHumidityNibbles()
{
    Protocol102 protocol;
    const Ranges ranges{
        {Sensors::TemperatureIn, {8, 15}},   // boundary pair 8..15 -> bit 1
        {Sensors::HumidityIn, {30, 50}},     // boundary pair 30..50 -> bit 2 of high nibble
    };

    const QVector<Frame> frames = splitFrames(protocol.buildWriteControlSettingsCommand(ranges));

    QCOMPARE(frames.size(), 2); // set-flags + save
    QCOMPARE(frames.at(0).data2, 0x19); // control-flags EEPROM address
    // Boundaries are {0,2,8,15,25,30} / {0,20,30,50,65,80}; a segment is flagged by
    // its LOWER boundary index, so 8..15 = temp bit 2 (0x04) and 30..50 = humidity
    // bit 2 in the high nibble (0x40) -> 0x44.
    QCOMPARE(frames.at(0).data1, 0x44);
}

void TestControlRangeWrites::protocol102AllChannelsDisabledWritesZeroFlags()
{
    Protocol102 protocol;
    const Ranges ranges{
        {Sensors::TemperatureIn, {0, 0}},
        {Sensors::HumidityIn, {0, 0}},
    };

    const QVector<Frame> frames = splitFrames(protocol.buildWriteControlSettingsCommand(ranges));

    QCOMPARE(frames.size(), 2);
    QCOMPARE(frames.at(0).data2, 0x19);
    QCOMPARE(frames.at(0).data1, 0x00);
}

QTEST_GUILESS_MAIN(TestControlRangeWrites)
#include "test_control_range_writes.moc"
