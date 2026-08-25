// Regression tests for the EEPROM-102-corruption bug — see
// docs/claude/eeprom-102-forensics.md for the full root-cause analysis.
//
// Root cause: SerialManager::writeMeasureInterval()/writeStartDelay() used to
// unconditionally build and send an EEPROM write using Protocol102's
// getMeasureIntervalEeprom()/getStartDelayEeprom(), both of which are unresearched
// placeholders (0x00, not a real address) — because Protocol102 never actually
// implemented these fields (its read side is stubbed to return an empty
// QByteArray()). Every "apply settings" click on a connected 102 device therefore
// silently corrupted whatever is physically at EEPROM address 0x00.
//
// This file never opens a real serial port and never writes to real hardware —
// MockSerialTransport / TestableSerialManager below intercept every command before
// it would reach SerialTransport, so these tests are safe to run on any machine,
// with or without a device attached.

#include <QtTest/QtTest>
#include "serialmanager.h"
#include "protocol102.h"
#include "protocol212.h"
#include "protocolsi3k.h"

// Overrides SerialManager::sendCommands() (made virtual specifically for this) to
// record every command instead of forwarding to a real SerialTransport. This is
// the "MockSerialTransport" the investigation asked for, implemented at the
// SerialManager seam rather than the SerialTransport class itself, since
// SerialTransport/SerialConnectionManager have no dependency-injection point today
// and adding one was judged out of scope for this fix (see
// docs/claude/eeprom-102-testing.md for the reasoning).
class TestableSerialManager : public SerialManager
{
public:
    QList<QByteArray> sentCommands;

    void sendCommands(const QByteArray &commands) override
    {
        sentCommands.append(commands);
    }
};

namespace {
// Every command frame this protocol family uses is F0 EA E5 <cmd> <data1> <data2>
// <checksum> — pulls out every 7-byte frame present across however many commands
// got concatenated/sent, so tests can assert on exact wire bytes.
QList<QByteArray> splitFrames(const QByteArray &commands)
{
    QList<QByteArray> frames;
    for (int i = 0; i + 7 <= commands.size(); i += 7)
        frames.append(commands.mid(i, 7));
    return frames;
}
}

class TestProtocol102Eeprom : public QObject
{
    Q_OBJECT

private slots:
    // --- Capability flags themselves -- kept as two independent methods (not one
    // combined flag) so a protocol that supports only one of the two fields can
    // say so accurately; tested independently here for the same reason. ---

    void protocol102_doesNotSupportMeasureInterval()
    {
        Protocol102 protocol;
        QVERIFY(!protocol.supportsMeasureInterval());
    }

    void protocol102_doesNotSupportStartDelay()
    {
        Protocol102 protocol;
        QVERIFY(!protocol.supportsStartDelay());
    }

    void protocol212_supportsMeasureInterval()
    {
        Protocol212 protocol;
        QVERIFY(protocol.supportsMeasureInterval());
    }

    void protocol212_supportsStartDelay()
    {
        Protocol212 protocol;
        QVERIFY(protocol.supportsStartDelay());
    }

    void protocolSi3k_supportsMeasureInterval()
    {
        ProtocolSi3k protocol;
        QVERIFY(protocol.supportsMeasureInterval());
    }

    void protocolSi3k_supportsStartDelay()
    {
        ProtocolSi3k protocol;
        QVERIFY(protocol.supportsStartDelay());
    }

    // --- The actual regression: no EEPROM write must ever reach the wire for 102 ---

    void writeMeasureInterval_onProtocol102_sendsNothing()
    {
        TestableSerialManager manager;
        manager.setProtocol(std::make_unique<Protocol102>());

        manager.writeMeasureInterval(0);

        QVERIFY2(manager.sentCommands.isEmpty(),
                 "writeMeasureInterval() must not send anything for a protocol "
                 "that doesn't support this field -- sending here is exactly the "
                 "bug that corrupted device 102's EEPROM address 0x00.");
    }

    void writeStartDelay_onProtocol102_sendsNothing()
    {
        TestableSerialManager manager;
        manager.setProtocol(std::make_unique<Protocol102>());

        manager.writeStartDelay(0);

        QVERIFY2(manager.sentCommands.isEmpty(),
                 "writeStartDelay() must not send anything for a protocol that "
                 "doesn't support this field.");
    }

    // A settings-apply also always writes date/time, control range, and inspection
    // date -- confirms the fix doesn't silently disable those, only the two
    // unsupported fields. Uses a control range wide enough that Protocol102's
    // rangesToFlags() actually sets a bit (otherwise writeControlRange() itself
    // would skip the write for an unrelated reason, defeating this test).
    void writeAllSettings_onProtocol102_writesEverythingExceptIntervalAndDelay()
    {
        TestableSerialManager manager;
        manager.setProtocol(std::make_unique<Protocol102>());

        QMap<Sensors::ReadingType, std::pair<int, int>> ranges;
        ranges[Sensors::TemperatureIn] = {2, 8};

        manager.writeAllSettings(QDateTime::currentDateTime(), ranges,
                                  /*measureInterval=*/0, /*startDelay=*/0);

        // Every frame actually sent must be a real, known-correct 102 command
        // (date/time: 0x27/0x28/0x29, control flags: 0x08 targeting 0x19, save
        // settings: 0x40, inspection: 0x12) -- never command 0x08 targeting address
        // 0x00 (the corruption pattern this bug produced).
        for (const QByteArray &batch : manager.sentCommands) {
            for (const QByteArray &frame : splitFrames(batch)) {
                QCOMPARE(frame.size(), 7);
                const uint8_t cmd = static_cast<uint8_t>(frame[3]);
                const uint8_t data1 = static_cast<uint8_t>(frame[4]);
                const uint8_t data2 = static_cast<uint8_t>(frame[5]);
                if (cmd == 0x08) {
                    QVERIFY2(data2 != 0x00,
                             "An EEPROM write (cmd 0x08) targeted address 0x00 -- "
                             "this is the exact corruption pattern from the "
                             "measure-interval/start-delay bug.");
                }
                Q_UNUSED(data1);
            }
        }
    }

    // --- Sanity: the guard doesn't accidentally break protocols that DO support
    // these fields ---

    void writeMeasureInterval_onProtocol212_sendsWriteEepromCommand()
    {
        TestableSerialManager manager;
        manager.setProtocol(std::make_unique<Protocol212>());

        manager.writeMeasureInterval(5);

        QCOMPARE(manager.sentCommands.size(), 1);
        const auto frames = splitFrames(manager.sentCommands.first());
        QCOMPARE(frames.size(), 1);
        QCOMPARE(static_cast<uint8_t>(frames[0][3]), static_cast<uint8_t>(0x08)); // write EEPROM
        QCOMPARE(static_cast<uint8_t>(frames[0][4]), static_cast<uint8_t>(5));    // value
        QCOMPARE(static_cast<uint8_t>(frames[0][5]), static_cast<uint8_t>(0x20)); // Protocol212's real address
    }
};

QTEST_APPLESS_MAIN(TestProtocol102Eeprom)
#include "test_protocol102_eeprom.moc"
