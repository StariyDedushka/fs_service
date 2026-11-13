// serialmanager.cpp
#include "serialmanager.h"
#include <QFile>
#include <QThread>

SerialManager::SerialManager(QObject *parent)
    : QObject(parent)
    , m_transport(new SerialTransport(this))
    , m_connection(std::make_unique<SerialConnectionManager>(
          m_transport,
          [this]() { return m_protocol.get(); },
          [this](const QByteArray &cmd, int interPacketMs, int globalMs) {
              return requestData(cmd, interPacketMs, globalMs);
          }))
{
    connect(m_transport, &SerialTransport::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        // ResourceError (device physically removed while the port is open) can
        // re-fire many times in a row for the same underlying event -- once the fd
        // enters that state, QSerialPort's platform-level notifier re-triggers
        // errorOccurred() on essentially every event-loop iteration until the port is
        // actually closed, which previously meant this handler's unconditional log
        // line flooded the log with dozens of identical "Serial transport error: 9"
        // entries per single physical disconnect. Only the first occurrence while
        // still open is new information/actionable; every one after that is the same
        // already-handled condition, so it's dropped entirely instead of logged again.
        if (error == QSerialPort::ResourceError) {
            if (!m_transport->isOpen())
                return;
            Logger::logWarning(QString("Serial transport error: %1").arg(static_cast<int>(error)));
            // Close directly rather than going through closeSerialPort()'s
            // resetSpeed(), which would try to negotiate a baud rate with a port that
            // no longer has a device on the other end and just block for its timeout.
            Logger::logWarning("Device appears to have been physically disconnected");
            stopPollTimer();
            m_transport->close();
            emit disconnected();
            return;
        }
        Logger::logWarning(QString("Serial transport error: %1").arg(static_cast<int>(error)));
    });

    connect(this, &SerialManager::deviceFound, this, [this](const QString&) {
        setupPollTimer();
    });
    connect(this, &SerialManager::readingStarted, this, &SerialManager::stopPollTimer);
    connect(this, &SerialManager::readingFinished, this, &SerialManager::setupPollTimer);
    // One-time wiring, not inside setupPollTimer() -- that function runs again on
    // every reconnect (via the deviceFound/readingFinished connections above), and a
    // connect() call living inside it would add another duplicate disconnected->
    // stopPollTimer connection each cycle (harmless individually, since
    // stopPollTimer() no-ops when already stopped, but an accumulating leak across
    // repeated reconnects regardless).
    connect(this, &SerialManager::disconnected, this, &SerialManager::stopPollTimer);
}

SerialManager::~SerialManager()
{
    closeSerialPort();
    delete m_pollTimer;
}

void SerialManager::setupPollTimer()
{
    if(m_pollTimer)
        return;
    m_pollTimer = new QTimer();
    m_pollTimer->setInterval(8 * 1000); // 8 seconds
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readTempHumid);
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readDateTimeFromDevice);
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::pollPorts);
    m_pollTimer->start();
}

void SerialManager::stopPollTimer()
{
    if(!m_pollTimer) return;
    m_pollTimer->stop();
    disconnect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readTempHumid);
    disconnect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readDateTimeFromDevice);
    delete m_pollTimer;
    m_pollTimer = nullptr;
}

void SerialManager::dumpLogsRaw(const QByteArray& raw)
{
    QFile file("logs_dump.bin");
    if(!file.open(QIODevice::WriteOnly)) {
        Logger::logWarning("Couldn't open the file for the raw log dump");
        return;
    }
    file.write(raw);
    file.close();
}

void SerialManager::setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol)
{
    m_protocol = std::move(protocol);
    if (m_protocol) {
        Logger::logInfo(QString("Protocol set: %1").arg(m_protocol->type()));
    }
}

QString SerialManager::type() const
{
    return m_protocol ? m_protocol->type() : QString();
}

uint8_t SerialManager::portNumber() const
{
    return m_transport->portNumber();
}


bool SerialManager::pollPorts() {
    if(m_transport->isOpen()) {
        readDeviceState();
        return true;
    }
    return false;
}

void SerialManager::initComPort()
{
    if (thread() != QThread::currentThread()) {
        qWarning() << "initComPort called from wrong thread!";
        QMetaObject::invokeMethod(this, &SerialManager::initComPort, Qt::QueuedConnection);
        return;
    }

    m_transport->initPort();
}

void SerialManager::setPortOpen(const QString& port) {
    if(!m_protocol)
        return;
    if(!m_transport->openNamed(port)) {
        Logger::logError("Couldn't force open serial port in SerialManager");
        return;
    }
    emit deviceFound(m_protocol->type(), port);
    Logger::logInfo("Force opened a serial port with an id of " + port);
    // Daemon hand-off path: the auto-search path calls updateAllData() itself after
    // identifyDevice(), but a forced open only opened the port. Without this the app
    // connected, showed the live date/time, and never downloaded the logs -- the
    // "device connected, no tables/data" symptom. updateAllData() ends with readLogs().
    updateAllData();
}

bool SerialManager::autoSearchComPorts()
{
    if (!m_protocol) {
        Logger::logError("No protocol set");
        return false;
    }

    auto result = m_connection->autoSearchComPorts();
    if (result.found) {
        emit deviceStateRead(result.state, result.state);
        emit deviceFound(result.deviceType, result.port);
        return true;
    }
    emit failedToConnect();
    return false;
}

bool SerialManager::autoSearchAllProtocols(const QMap<QString, std::function<std::unique_ptr<AbstractSerialProtocol>()>> &factories)
{
    if (factories.isEmpty()) {
        Logger::logError("autoSearchAllProtocols: no protocols registered");
        emit failedToConnect();
        return false;
    }

    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        if (!m_transport->openNamed(info.portName()))
            continue;

        bool sawAnyResponse = false;
        // A protocol type known to support switching baud rate, seen among this
        // port's responses -- si3k doesn't support it at all (buildSetBaudRateCommand
        // returns empty), so it can never usefully drive a recovery attempt below.
        QString recoveryCandidateType;

        for (auto it = factories.constBegin(); it != factories.constEnd(); ++it) {
            auto candidate = it.value()();
            if (!candidate) continue;
            setProtocol(std::move(candidate));

            QByteArray probe = requestData(m_protocol->buildHandshakeCommand(), 70, 600);
            if (!probe.isEmpty()) {
                sawAnyResponse = true;
                if (recoveryCandidateType.isEmpty() && !m_protocol->buildSetBaudRateCommand(115200).isEmpty())
                    recoveryCandidateType = it.key();
            }

            if (m_protocol->isValidHandshakeResponse(probe)) {
                auto identify = m_connection->identifyDevice();
                if (identify.success) {
                    emit deviceStateRead(identify.state, identify.state);
                    emit deviceFound(identify.deviceType, info.portName());
                    return true;
                }
            }
        }

        // Nothing matched at the port's current baud rate. If at least one probe
        // above got a real, non-empty response -- not silence/timeout -- this port
        // likely has an actual device on it, just possibly stuck at a mismatched baud
        // rate left over from an interrupted previous session, rather than nothing
        // connected at all. Only attempt this for ports that showed real signs of
        // life -- the overwhelming majority of a scan is ports that never respond at
        // all (or don't even open), and this recovery dance costs several extra
        // round trips that would be pure waste there.
        if (sawAnyResponse && !recoveryCandidateType.isEmpty()) {
            Logger::logWarning(QString("Port %1: got a response but no protocol matched -- "
                                        "trying baud-mismatch recovery").arg(info.portName()));
            setProtocol(factories.value(recoveryCandidateType)());
            // Always resyncs the PC side back to 9600 by the time it returns,
            // regardless of whether it actually found anything -- safe to
            // unconditionally re-scan every candidate afterward either way.
            m_connection->tryRecoverFromSpeedConflict();

            for (auto it = factories.constBegin(); it != factories.constEnd(); ++it) {
                auto candidate = it.value()();
                if (!candidate) continue;
                setProtocol(std::move(candidate));
                auto identify = m_connection->identifyDevice();
                if (identify.success) {
                    emit deviceStateRead(identify.state, identify.state);
                    emit deviceFound(identify.deviceType, info.portName());
                    return true;
                }
            }
        }

        m_transport->close();
    }

    Logger::logError("autoSearchAllProtocols found no devices");
    emit failedToConnect();
    return false;
}

void SerialManager::manualPortConnect()
{
    if (!m_protocol) return;
    if (m_transport->open()) {
        auto result = m_connection->identifyDevice();
        if (result.success) {
            emit deviceStateRead(result.state, result.state);
            updateAllData();
        }
    }
}

void SerialManager::closeSerialPort()
{
    if (m_transport->isOpen()) {
        m_connection->resetSpeed();
        m_transport->clear(QSerialPort::AllDirections);
        m_transport->close();
        emit disconnected();
    }
}

bool SerialManager::tryRecoverFromSpeedConflict()
{
    return m_connection->tryRecoverFromSpeedConflict();
}

QByteArray SerialManager::requestData(const QByteArray &commands,
                                      int interPacketTimeoutMs,
                                      int globalTimeoutMs)
{
    return m_transport->requestData(commands, interPacketTimeoutMs, globalTimeoutMs,
        [this](const QByteArray &response) {
            return m_protocol && m_protocol->parseForError(response);
        });
}

QList<QByteArray> SerialManager::splitCommands(const QByteArray& commands)
{
    return SerialTransport::splitCommands(commands);
}

void SerialManager::sendCommands(const QByteArray &commands)
{
    m_transport->sendCommands(commands);
}

void SerialManager::writeDateTime(const QDateTime &dateTime)
{
    if (!m_protocol) return;
    QByteArray commands = m_protocol->buildSetDateTimeCommands(dateTime);
    sendCommands(commands);
}

void SerialManager::writeControlRange(const QMap<Sensors::ReadingType, std::pair<int, int>> &ranges)
{
    if (!m_protocol) return;

    std::map<Sensors::ReadingType, std::pair<int, int>> filtered;

    QList<Sensors::ReadingType> types = {
        Sensors::TemperatureIn,
        Sensors::TemperatureOut,
        Sensors::HumidityIn,
        Sensors::HumidityOut
    };

    for (const auto &type : types) {
        if (m_protocol->hasControlRange(type) && ranges.contains(type)) {
            // Deliberately no "skip 0,0" filter: {0,0} (102) and {-110,-110} (212)
            // are the real "контроль выключен" encodings, and the whole point of the
            // disable-control feature (complaint R7) is that writing them must reach
            // the device. A type that was never read simply isn't present in the map.
            filtered[type] = ranges[type];
            Logger::logInfo(QString("Writing control range: type %1 = %2..%3")
                                .arg(static_cast<int>(type))
                                .arg(ranges[type].first)
                                .arg(ranges[type].second));
        }
    }

    if (filtered.empty()) {
        Logger::logWarning("No control ranges to write");
        return;
    }

    QByteArray commands = m_protocol->buildWriteControlSettingsCommand(filtered);
    sendCommands(commands);
    Logger::logInfo("Control settings written successfully");
}

void SerialManager::writeMeasureInterval(int minutes)
{
    if (!m_protocol) return;
    // See docs/claude/eeprom-102-forensics.md: without this guard, a protocol whose
    // getMeasureIntervalEeprom() is an unresearched placeholder (not a real address)
    // still got an unconditional EEPROM write to that placeholder on every settings
    // apply -- this is what corrupted device 102's EEPROM. Matches the same
    // per-field capability check writeControlRange() already uses (hasControlRange()).
    if (!m_protocol->supportsMeasureInterval()) {
        Logger::logWarning("writeMeasureInterval: not supported by this protocol, skipping EEPROM write");
        return;
    }
    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(minutes),
        m_protocol->getMeasureIntervalEeprom());
    sendCommands(command);
}

void SerialManager::writeStartDelay(int minutes)
{
    if (!m_protocol) return;
    // See writeMeasureInterval() above -- same guard, same reason.
    if (!m_protocol->supportsStartDelay()) {
        Logger::logWarning("writeStartDelay: not supported by this protocol, skipping EEPROM write");
        return;
    }
    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(minutes),
        m_protocol->getStartDelayEeprom());
    sendCommands(command);
    Logger::logInfo(QString("Writing start delay: %1").arg(minutes));
}

void SerialManager::writeAllSettings(const QDateTime &dateTime,
                                     const QMap<Sensors::ReadingType, std::pair<int, int>> &ranges,
                                     int measureInterval, int startDelay)
{
    writeDateTime(dateTime);
    writeControlRange(ranges);
    writeMeasureInterval(measureInterval);
    writeStartDelay(startDelay);
    // Deliberately no writeInspectionDate() here any more: the verification (поверка)
    // date is factory calibration data and is read-only for the user (customer's
    // decision). writeAllSettings() used to record a fresh "inspection" on every
    // settings save, which let the user create unlimited поверки by repeatedly
    // pressing "Записать настройки" -- exactly what the customer complained about.

    const QStringList failedFields = verifySettingsWrite(dateTime, ranges, measureInterval, startDelay);
    if (failedFields.isEmpty())
        Logger::logInfo("Settings write verified: every field read back matches");
    else
        Logger::logWarning("Settings write verification FAILED for: " + failedFields.join(", "));
    emit settingsWriteFinished(failedFields.isEmpty(), failedFields);
}

QStringList SerialManager::verifySettingsWrite(const QDateTime &dateTime,
                                               const QMap<Sensors::ReadingType, std::pair<int, int>> &ranges,
                                               int measureInterval, int startDelay)
{
    QStringList failed;
    if (!m_protocol) return failed;

    // Date/time -- minute precision on the wire (see decodeDateTime()); allow a
    // couple of minutes' tolerance for the write/verify round trip itself.
    {
        QByteArray cmd = m_protocol->buildCommand(m_protocol->getReadDateTimeCommand(), 0, 0);
        QByteArray response = requestData(cmd, 70, 1800);
        if (response.size() < 5) {
            failed << "dateTime";
        } else {
            QDateTime readBack = m_protocol->decodeDateTime(response);
            if (!readBack.isValid() || qAbs(readBack.secsTo(dateTime)) > 120) {
                failed << "dateTime";
            }
        }
    }

    // Control ranges -- reuses the same per-protocol dispatch readControlRange()
    // uses (control-flags byte for 102, discrete range commands for 212/si3k), read
    // synchronously here and compared against what writeControlRange() sent instead
    // of just being re-broadcast as fresh "current" values.
    if (m_protocol->supportsControlFlags()) {
        const uint8_t addr = m_protocol->getControlFlagsEeprom();
        const uint8_t len = m_protocol->getControlFlagsEepromLength();
        QByteArray buf;
        bool ok = true;
        for (int i = 0; i < len; ++i) {
            QByteArray response = requestData(m_protocol->buildReadEepromCommand(addr + i), 80, 6000);
            if (response.isEmpty()) { ok = false; break; }
            buf.append(response);
        }
        if (!ok) {
            failed << "controlRange";
        } else {
            const uint8_t flags = m_protocol->parseControlFlags(buf);
            const auto decoded = m_protocol->decodeControlFlags(flags);
            for (auto it = ranges.constBegin(); it != ranges.constEnd(); ++it) {
                if (it.value().first == 0 && it.value().second == 0) continue;
                auto found = decoded.find(it.key());
                if (found == decoded.end() || found->second.first != it.value().first || found->second.second != it.value().second) {
                    failed << "controlRange";
                    break;
                }
            }
        }
    } else if (m_protocol->supportsControlRanges()) {
        QByteArray response = requestData(m_protocol->buildControlRangeReadCommand(), 60, 2000);
        if (response.isEmpty()) {
            failed << "controlRange";
        } else {
            for (auto it = ranges.constBegin(); it != ranges.constEnd(); ++it) {
                if (!m_protocol->hasControlRange(it.key())) continue;
                if (it.value().first == 0 && it.value().second == 0) continue;
                auto [lower, upper] = m_protocol->parseControlRange(it.key(), response);
                if (lower != it.value().first || upper != it.value().second) {
                    failed << "controlRange";
                    break;
                }
            }
        }
    }

    // Measure interval / start delay -- byte-exact EEPROM values, only for
    // protocols that actually support writing them (protocol 102's are false --
    // see protocol102.h -- so neither is written or verified for it). Deliberately
    // reads back via the same generic buildReadEepromCommand(address) primitive
    // writeMeasureInterval()/writeStartDelay() write through -- NOT
    // buildReadMeasureIntervalCommand()/buildReadStartDelayCommand(), which are
    // real for si3k but unimplemented stubs (return an empty QByteArray) for 212,
    // and would misreport every 212 write as a verification failure.
    if (m_protocol->supportsMeasureInterval()) {
        QByteArray response = requestData(m_protocol->buildReadEepromCommand(m_protocol->getMeasureIntervalEeprom()), 80, 1200);
        if (response.isEmpty() || static_cast<uint8_t>(response[0]) != static_cast<uint8_t>(measureInterval)) {
            failed << "measureInterval";
        }
    }
    if (m_protocol->supportsStartDelay()) {
        QByteArray response = requestData(m_protocol->buildReadEepromCommand(m_protocol->getStartDelayEeprom()), 80, 1200);
        if (response.isEmpty() || static_cast<uint8_t>(response[0]) != static_cast<uint8_t>(startDelay)) {
            failed << "startDelay";
        }
    }

    return failed;
}

void SerialManager::readControlFlags()
{
    if (!m_protocol) return;

    const uint8_t addr = m_protocol->getControlFlagsEeprom();
    const uint8_t len = m_protocol->getControlFlagsEepromLength();

    QByteArray buf;
    for (int i = 0; i < len; ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(addr + i);
        QByteArray response = requestData(cmd, 80, 6000);
        if (response.isEmpty()) {
            Logger::logError("Failed to read control flags");
            return;
        }
        buf.append(response);
    }

    uint8_t flags = m_protocol->parseControlFlags(buf);

    QString flagsStr;
    for (int i = 0; i < 8; ++i) {
        if (flags & (1 << i)) {
            flagsStr += QString(" %1").arg(i + 1);
        }
    }
    Logger::logInfo(QString("Control flags read: 0x%1 (channels:%2)")
                        .arg(flags, 2, 16, QChar('0'))
                        .arg(flagsStr.isEmpty() ? " none" : flagsStr));

    emit controlRangeReadFinished(Sensors::Flags, flags, flags);

    // The raw flags byte above is the diagnostic value (getControlFlags() on
    // DeviceStatus); nothing turned it into the actual per-sensor bounds the
    // DevicePage sliders/combo bind to until now -- decodeControlFlags() is the
    // inverse of whatever encoded ranges into that byte in the first place.
    const auto decoded = m_protocol->decodeControlFlags(flags);
    for (auto it = decoded.begin(); it != decoded.end(); ++it) {
        emit controlRangeReadFinished(it->first, it->second.first, it->second.second);
    }
    // An all-zero flags byte means both channels are switched off. decodeControlFlags
    // then returns nothing at all, so emit explicit {0,0} bounds -- without that,
    // DeviceStatus keeps stale/empty ranges and the UI/report can neither show "нет
    // контроля" nor write the disabled state back (complaint R7).
    if (decoded.find(Sensors::TemperatureIn) == decoded.end())
        emit controlRangeReadFinished(Sensors::TemperatureIn, 0, 0);
    if (decoded.find(Sensors::HumidityIn) == decoded.end())
        emit controlRangeReadFinished(Sensors::HumidityIn, 0, 0);

    // readControlRanges() (the supportsControlRanges() sibling path, used by
    // 212/si3k) already emits this at its own end; readControlFlags() didn't,
    // leaving nothing to ever signal "control range read done" for 102.
    emit allControlRangesReadFinished();
}

void SerialManager::readControlRanges()
{
    if (!m_protocol) return;

    QByteArray cmd = m_protocol->buildControlRangeReadCommand();
    Logger::logInfo(QString("ControlRange cmd hex: %1").arg(QString(cmd.toHex(' '))));

    QByteArray response = requestData(cmd, 60, 2000);
    Logger::logInfo(QString("ControlRange response hex: %1 (size=%2)").arg(QString(response.toHex(' '))).arg(response.size()));

    if (response.isEmpty()) {
        Logger::logError("Reading control ranges failed: empty");
        return;
    }

    QList<Sensors::ReadingType> types {
        Sensors::TemperatureIn,
        Sensors::TemperatureOut,
        Sensors::HumidityIn,
        Sensors::HumidityOut
    };

    for(const auto type : types) {
        if(m_protocol->hasControlRange(type)) {
            auto [lower, upper] = m_protocol->parseControlRange(type, response);
            // Field diagnostics: the raw response hex alone doesn't show which sensor
            // the bytes ended up on, so log the decoded pair per type too (R11/R13
            // come back as "report vs device" disputes; this is the line to compare).
            Logger::logInfo(QString("Control range read: type %1 = %2..%3")
                                .arg(static_cast<int>(type)).arg(lower).arg(upper));
            emit controlRangeReadFinished(type, lower, upper);
        }
    }

    emit allControlRangesReadFinished();
}

void SerialManager::readControlRange()
{
    if (!m_protocol) return;

    if (m_protocol->supportsControlFlags()) {
        readControlFlags();
    }
    else if (m_protocol->supportsControlRanges()) {
        readControlRanges();
    }
    else {
        Logger::logWarning("Protocol doesn't support any control settings");
    }
}

void SerialManager::readTimezone()
{
    if (!m_protocol) return;

    if (m_protocol->getTimezoneEepromLength() == 0) {
        Logger::logInfo("Protocol doesn't support timezone");
        emit timezoneReadFinished(0);
        return;
    }

    QByteArray allData;
    for (int i = 0; i < m_protocol->getTimezoneEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(m_protocol->getTimezoneEepromStart() + i);
        QByteArray response = requestData(cmd, 50, 800);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        int tz = m_protocol->parseTimezone(allData);
        emit timezoneReadFinished(tz);
    }
}

void SerialManager::readInspectionDate()
{
    if (!m_protocol) return;

    QByteArray sizeCmd = m_protocol->buildReadInspectionSizeCommand();
    QByteArray sizeResponse = requestData(sizeCmd, 60, 1000);

    int size = m_protocol->parseInspectionSize(sizeResponse);
    if (size <= 0) {
        Logger::logInfo("No Inspections data available");
        emit inspectionDatesReadFinished({});
        return;
    }

    Logger::logInfo(QString("Inspections count: %1").arg(size));

    QByteArray cmd = m_protocol->buildReadInspectionCommand();
    QByteArray response = requestData(cmd, 60, 3000);

    if (response.isEmpty()) {
        Logger::logError("Received Inspection data is empty");
        return;
    }

    auto inspections = m_protocol->parseInspectionDateTime(response, m_lastLogStartTime);

    QVector<Data::Inspection> result;
    result.reserve(inspections.size());
    for (const auto &[startSecs, endSecs] : inspections) {
        result.append({startSecs, endSecs});
        Logger::logInfo(QString("Inspection: %1 - %2")
                            .arg(QDateTime::fromSecsSinceEpoch(startSecs).toString("dd.MM.yyyy hh:mm"))
                            .arg(QDateTime::fromSecsSinceEpoch(endSecs).toString("dd.MM.yyyy hh:mm")));
    }

    emit inspectionDatesReadFinished(result);
}

void SerialManager::readVerificationDate()
{
    if (!m_protocol || !m_protocol->supportsVerificationDate())
        return;

    // Layout confirmed against the customer's reference tool (FSTool,
    // SerialPortManager::getVerificationDate()): a "date is set" flag byte at 0x4D
    // (1 = set, 0 = not set), then four BCD bytes at 0x12..0x15 for
    // year/100, year%100, month, day. Read byte-by-byte through the same
    // buildReadEepromCommand()/requestData() primitive every other EEPROM read in
    // this class already uses (our command variant reads one byte per request).
    const QByteArray flag = requestData(
        m_protocol->buildReadEepromCommand(m_protocol->getVerificationDateFlagEeprom()), 80, 6000);
    if (flag.isEmpty() || static_cast<uint8_t>(flag.at(0)) != 1) {
        Logger::logInfo("Verification date: not set on the device (flag="
                        + QString::number(flag.isEmpty() ? -1 : static_cast<uint8_t>(flag.at(0)))
                        + ")");
        emit verificationDateReadFinished(QDate());
        return;
    }

    QByteArray raw;
    const uint8_t start = m_protocol->getVerificationDateEepromStart();
    for (uint8_t i = 0; i < 4; ++i) {
        const QByteArray part = requestData(m_protocol->buildReadEepromCommand(start + i), 80, 6000);
        if (part.isEmpty()) {
            Logger::logWarning("Verification date: incomplete date read");
            emit verificationDateReadFinished(QDate());
            return;
        }
        raw.append(part.at(0));
    }

    auto bcdToInt = [](uint8_t value) {
        return static_cast<int>((value >> 4) * 10 + (value & 0x0F));
    };
    Logger::logInfo("Verification date raw BCD bytes: " + QString(raw.toHex(' ')));
    const QDate date(bcdToInt(static_cast<uint8_t>(raw.at(0))) * 100 + bcdToInt(static_cast<uint8_t>(raw.at(1))),
                     bcdToInt(static_cast<uint8_t>(raw.at(2))),
                     bcdToInt(static_cast<uint8_t>(raw.at(3))));
    Logger::logInfo("Verification date: " + (date.isValid() ? date.toString("dd.MM.yyyy") : QStringLiteral("invalid")));
    emit verificationDateReadFinished(date.isValid() ? date : QDate());
}

void SerialManager::writeInspectionDate()
{
    if (!m_protocol) return;

    for(uint8_t i = 0; i < m_protocol->getInspectionEepromLength(); ++i){
        sendCommands(m_protocol->buildWriteInspectionCommand(i));
    }
    Logger::logWarning("Set new Inspection date from storage");
}

void SerialManager::readMeasureInterval()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildReadMeasureIntervalCommand();
    if(command.isEmpty()) {
        Logger::logInfo("Protocol doesn't support measure intervals");
        emit intervalReadFinished(m_measureInterval);
        return;
    }
    QByteArray response = requestData(command, 60, 1200);

    m_measureInterval = 1;
    if (!response.isEmpty()) {
        int interval = static_cast<uint8_t>(response[0]);
        // Emit the device's real (possibly 0/unconfigured) value untouched — this is
        // display data, and hiding a genuine misconfiguration would just make it
        // invisible to the user instead of something they can notice and fix on the
        // device. But m_measureInterval is also what readLogs()/parseLogs() multiplies
        // per log point to compute each point's timestamp — a stored 0 there would make
        // every log point's timestamp identical (confirmed against a real si3k device:
        // 160 raw points, all with the exact same timestamp), which then makes the
        // chart's time-range slider have no effect at all (its cut math divides by a
        // start/end span of zero). 0 minutes between measurements isn't physically
        // meaningful under any reading, so only the internal parsing value falls back
        // to the existing safe default here — nothing about how the byte is decoded or
        // what's shown to the user changes.
        if (interval > 0) {
            m_measureInterval = interval;
        } else {
            Logger::logWarning("Device reported a measure interval of 0 minutes — keeping the "
                               "internal 1-minute fallback for log timestamps; the device's own "
                               "(likely unconfigured) value is still reported as read");
        }
        emit intervalReadFinished(interval);
    }
}

void SerialManager::readStartDelay()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildReadStartDelayCommand();
    if(command.isEmpty()) {
        Logger::logInfo("Protocol doesn't support start delays");
        return;
    }
    QByteArray response = requestData(command, 50, 1000);

    if (!response.isEmpty()) {
        int delay = static_cast<uint8_t>(response[0]);
        emit startDelayReadFinished(delay);
    }
}

void SerialManager::readDateTimeFromDevice()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildCommand(m_protocol->getReadDateTimeCommand(), 0, 0);
    QByteArray response = requestData(command, 70, 1800);

    if (response.size() >= 5) {
        QDateTime dt = m_protocol->decodeDateTime(response);
        Logger::logInfo(QString("Device date/time: %1").arg(dt.toString()));
        emit dateTimeReadFinished(dt);
    }
}

void SerialManager::readFirmwareVersion()
{
    if (!m_protocol) return;

    QByteArray allData;
    for (int i = 0; i < m_protocol->getFirmwareEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadFirmwareCommand(i);
        QByteArray response = requestData(cmd, 60, 1000);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        QString version = m_protocol->parseFirmwareVersion(allData);
        emit firmwareVersionReadFinished(version);
    }
}

void SerialManager::readSerialNumber()
{
    if (!m_protocol) return;

    if (m_protocol->getSerialNumberEepromLength() == 0) {
        Logger::logInfo("Device has no serial number in EEPROM");
        return;
    }

    Logger::logInfo("Reading serial number...");

    QByteArray snBytes;

    for (int i = 0; i < m_protocol->getSerialNumberEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadSerialNumberCommand(i);
        QByteArray response = requestData(cmd, 80, 2000);
        if (response.isEmpty()) {
            Logger::logError(QString("Failed to read serial number byte %1").arg(i));
            return;
        }
        if(response.size() <= 1)
            snBytes.append(response.at(0));
        else
            snBytes.append(response);
    }

    Logger::logInfo(QString("SN bytes: %1").arg(QString(snBytes.toHex(' '))));

    QString sn = m_protocol->parseSerialNumber(snBytes);
    emit serialNumberReadFinished(sn);
    Logger::logInfo(QString("Serial number: %1").arg(sn));
}

void SerialManager::readTempHumid()
{
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildGetTempHumidCommand();
    QByteArray response = requestData(cmd, 100, 1200);
    if(!response.isEmpty()) {
        float tempIn = m_protocol->parseTemperatureHumidity(Sensors::TemperatureIn, response);
        float tempOut = m_protocol->parseTemperatureHumidity(Sensors::TemperatureOut, response);
        float humidIn = m_protocol->parseTemperatureHumidity(Sensors::HumidityIn, response);
        float humidOut = m_protocol->parseTemperatureHumidity(Sensors::HumidityOut, response);
        if(tempIn != 0)
            emit measurementRead(Sensors::TemperatureIn, tempIn);
        if(tempOut != 0)
            emit measurementRead(Sensors::TemperatureOut, tempOut);
        if(humidIn != 0)
            emit measurementRead(Sensors::HumidityIn, humidIn);
        if(humidOut != 0)
            emit measurementRead(Sensors::HumidityOut, humidOut);
    }
}

void SerialManager::readLogs()
{
    if (!m_protocol) return;
    emit logsReadStarted();
    QElapsedTimer timer;

    m_connection->setHighBaudRate();

    timer.start();
    // 10s was too tight for a large archive still actively streaming in -- FSTool's
    // equivalent (readFlashAddr) has no fixed total-time cap at all, only a
    // no-progress-for-a-while giveup, so a device with enough logged history could
    // get cut off mid-transfer here well before it actually finished, corrupting the
    // tail of the read and leaving the device mid-transmission for whatever command
    // comes next. Raised to 60s as a lower-risk fix than restructuring requestData()
    // into a fully progress-based wait (which every other, much smaller call through
    // this shared method would also inherit).
    QByteArray response = requestData(m_protocol->buildReadLogsCommand(), 100, 60000);

    if (response.isEmpty()) {
        Logger::logWarning("Received empty log data");
        m_connection->resetSpeed(); // don't leave the link stuck at 115200 on a failed download
        emit logsReadFailed();
        return;
    }

    response.append(';');

    // Currently only si3k has a non-zero getLogTimestampEepromLength() (8 -- one
    // round trip per byte, see docs/claude/windows-epoch-forensics.md); 102/212
    // both return 0 here and this loop never runs for them, since they read their
    // log's start date from a header already embedded in the main log response
    // instead. A failed/timed-out single-byte read used to be silently padded with
    // a fake 0x00 byte, with no record anywhere that it happened -- if the device's
    // real timestamp byte at that position was ever actually 0x00 this is
    // indistinguishable from a genuine read, but logging every occurrence at least
    // makes a *consistent* run of failures (e.g. from a serial link with higher
    // per-request latency than this fixed 800ms cap allows for) visible instead of
    // manifesting only as a silently wrong displayed log date range downstream.
    QByteArray timestampData;
    bool anyTimestampByteFailed = false;
    for (int i = 0; i < m_protocol->getLogTimestampEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadLogTimestampCommand(i);
        QByteArray r = requestData(cmd, 70, 800);
        if (r.isEmpty()) {
            anyTimestampByteFailed = true;
            Logger::logWarning(QString("readLogs: log-timestamp byte %1/%2 read failed (empty response) "
                                       "-- substituting 0x00, log date range may be wrong")
                                   .arg(i + 1)
                                   .arg(m_protocol->getLogTimestampEepromLength()));
        }
        timestampData.append(r.isEmpty() ? QByteArray(1, 0) : r);
    }
    if (anyTimestampByteFailed) {
        Logger::logWarning("readLogs: one or more log-timestamp bytes failed to read -- "
                           "the displayed log start/end date range for this download may be incorrect.");
    }
    response.append(timestampData);

    // dumpLogsRaw(response);

    if(m_protocol->integratedControlRange()) {
        auto range1 = m_protocol->parseControlRange(Sensors::TemperatureIn, response);
        emit controlRangeReadFinished(Sensors::TemperatureIn, range1.first, range1.second);

        auto range2 = m_protocol->parseControlRange(Sensors::TemperatureOut, response);
        emit controlRangeReadFinished(Sensors::TemperatureOut, range2.first, range2.second);

        auto range3 = m_protocol->parseControlRange(Sensors::HumidityIn, response);
        emit controlRangeReadFinished(Sensors::HumidityIn, range3.first, range3.second);

        auto range4 = m_protocol->parseControlRange(Sensors::HumidityOut, response);
        emit controlRangeReadFinished(Sensors::HumidityOut, range4.first, range4.second);
    }

    auto logs = m_protocol->parseLogs(response, m_measureInterval);

    for (int i = 1; i < logs.size(); i++) {
        qint64 gap = logs[i].timestamp - logs[i-1].timestamp;
        qint64 expectedGap = m_measureInterval * 60 * logs[i-1].amount;

        if (gap > expectedGap + m_measureInterval * 60) {
            Logger::logInfo(QString("Inspection found: gap=%1 sec, expected=%2 sec")
                                .arg(gap).arg(expectedGap));
            logs[i].isInspectionPoint = true;
        }
    }
    Logger::logInfo(QString("Parsed %1 log points").arg(logs.size()));

    qint64 elapsed = timer.elapsed();
    int bytes = logs.size() * sizeof(logs.first());
    float speed_kbps = (bytes * 8.0f) / (elapsed / 1000.0f) / 1000.0f;

    Logger::logInfo(QString("Block transfer: %1 bytes in %2 ms = %3 Kbps")
                        .arg(bytes).arg(elapsed).arg(speed_kbps, 0, 'f', 2));
    if (!logs.isEmpty()) {
        m_lastLogStartTime = logs.first().timestamp;
        emit logDataReady(logs);
    }

    m_connection->resetSpeed(); // CRITICAL: without this a deadlock is possible

    emit logsReadFinished();
}

void SerialManager::readDeviceState()
{
    if (!m_protocol) return;

    QByteArray data_state = requestData(m_protocol->buildReadStateCommand());
    QByteArray data_prestate = requestData(m_protocol->buildReadPreStateCommand());

    Device::DeviceState prestate = static_cast<Device::DeviceState>(m_protocol->parseDevicePrevState(data_prestate));
    Device::DeviceState state = static_cast<Device::DeviceState>(m_protocol->parseDeviceState(data_state));
    emit deviceStateRead(state, prestate);
}

void SerialManager::updateAllData()
{
    if (!m_transport->isOpen()) return;

    readDeviceState();
    emit readingStarted();
    readTimezone();
    readDateTimeFromDevice();
    readMeasureInterval();
    readStartDelay();
    readControlRange();
    readSerialNumber();
    readFirmwareVersion();
    readInspectionDate();
    readVerificationDate();
    readTempHumid();
    readLogs();
    readDeviceState();

    emit readingFinished();
}

void SerialManager::delay(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
