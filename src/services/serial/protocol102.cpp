// protocols/102/protocol102.cpp
#include "protocol102.h"
#include "serialmanager.h"

Protocol102::Protocol102(QObject *parent)
    : AbstractSerialProtocol(parent)
{
}

QByteArray Protocol102::buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const
{
    QByteArray cmd;
    cmd.resize(7);
    cmd[0] = 0xF0;
    cmd[1] = 0xEA;
    cmd[2] = 0xE5;
    cmd[3] = static_cast<char>(command);
    cmd[4] = static_cast<char>(data1);
    cmd[5] = static_cast<char>(data2);
    cmd[6] = static_cast<char>(calculateChecksum(command, data1, data2));
    return cmd;
}

bool Protocol102::isValidHandshakeResponse(const QByteArray &response) const
{
    if (response.size() < 3) return false;

    return response.left(3) == "102";
}

QByteArray Protocol102::buildHandshakeCommand() const {
    return buildCommand(getHandshakeCommand(), 0, 0);
}

bool Protocol102::parseForError(const QByteArray& response) const {
    return false;
}

QString Protocol102::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "102";
}

QByteArray Protocol102::encodeDateTime(const QDateTime &dateTime) const
{
    QByteArray result;
    result.append(static_cast<char>(dateTime.time().hour()));
    result.append(static_cast<char>(dateTime.time().minute()));
    result.append(static_cast<char>(dateTime.date().day()));
    result.append(static_cast<char>(dateTime.date().month()));
    result.append(static_cast<char>(dateTime.date().year() % 100));
    return result;
}

QDateTime Protocol102::decodeDateTime(const QByteArray &data) const
{
    if (data.size() < 5) return QDateTime();
    QDateTime dt;
    dt.setTime(QTime(static_cast<uint8_t>(data[0]), static_cast<uint8_t>(data[1]), 0));
    dt.setDate(QDate(2000 + static_cast<uint8_t>(data[4]),
                     static_cast<uint8_t>(data[3]),
                     static_cast<uint8_t>(data[2])));
    return dt;
}

QByteArray Protocol102::buildSetDateTimeCommands(const QDateTime &dt) const
{
    QByteArray encoded = encodeDateTime(dt);
    QByteArray commands;

    if (encoded.size() >= 5) {
        commands.append(buildCommand(getWriteDateTimeCommand(),
                                     static_cast<uint8_t>(encoded[0]),
                                     static_cast<uint8_t>(encoded[1])));
        commands.append(buildCommand(0x28, static_cast<uint8_t>(encoded[4]), 0));
        commands.append(buildCommand(0x29, static_cast<uint8_t>(encoded[3]),
                                     static_cast<uint8_t>(encoded[2])));
    }
    return commands;
}

QByteArray Protocol102::buildReadEepromCommand(uint8_t shift) const
{
    return buildCommand(getReadEepromCommand(), 0, shift);
}

QByteArray Protocol102::buildReadLogTimestampCommand(uint8_t shift) const
{
    Q_UNUSED(shift)
    return QByteArray();
}

QByteArray Protocol102::buildReadSerialNumberCommand(uint8_t shift)
{
    Q_UNUSED(shift)
    return buildCommand(getReadSerialNumberCommand(), 0, 0);
}

QByteArray Protocol102::buildReadFirmwareCommand(uint8_t shift)
{
    Q_UNUSED(shift)
    return buildCommand(getReadFirmwareCommand(), 0, 0);
}

QByteArray Protocol102::buildWriteEepromCommand(uint8_t value, uint8_t shift) const
{
    return buildCommand(getWriteEepromCommand(), value, shift);
}

QByteArray Protocol102::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray Protocol102::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QByteArray Protocol102::buildReadMeasureIntervalCommand() const
{
    return QByteArray();
}

QByteArray Protocol102::buildReadStartDelayCommand() const
{
    return QByteArray();
}

QByteArray Protocol102::buildGetTempHumidCommand() const
{
    return buildCommand(getReadTempHumidCommand(), 0, 0);
}

ProcessedLogBatch Protocol102::parseLogs(const QByteArray &data, int interval)
{
    Q_UNUSED(interval);

    ProcessedLogBatch result;
    if (data.isEmpty() || data.size() < 27) { // Минимальный размер: заголовок (21 + 16 бит) + хотя бы одна запись (6 байт)
        return {};
    }

    // --- Извлечение базовой временной метки из заголовка блока ---
    // REVERTED: an earlier attempt here treated every flags==2/3 "service" record
    // throughout the whole archive as a fresh timestamp checkpoint (modeled on
    // FSTool's SerialPortManager::getBlock(), a *different* code path used there for
    // a from/to date-range summary, not full per-point log data). That was wrong for
    // this archive format: Protocol212::parseLogs() -- confirmed working -- uses this
    // exact single-header-read algorithm, and Protocol102's own parseControlRange()
    // independently confirms flags==2/3 records elsewhere in the stream carry a
    // control-range bitmask ("R"), not a timestamp, at the very same bit offsets --
    // so re-decoding them as fresh days/minutes on every occurrence was reading the
    // wrong field and produced an even-more-wrong result (a 3933-point archive
    // collapsed into a reported 44-minute span). Back to the original: the archive's
    // only real timestamp header is the very first 6-byte record (offset 0), which
    // packs flags(4 bits) + control-range cntrl+R(17 bits) + this DaysAfter2015(16
    // bits) + Minutes(11 bits) = 48 bits exactly -- one record, read once.
    uint8_t from = 21;
    uint8_t startBit = from;
    uint16_t DaysAfter2015 = selectBits(const_cast<QByteArray&>(data), startBit, 16, 0);
    uint16_t Minutes = selectBits(const_cast<QByteArray&>(data), startBit, 11, 0);

    Logger::logInfo(QString("Protocol102::parseLogs header: DaysAfter2015=%1 Minutes=%2 "
                             "first16B=%3")
                         .arg(DaysAfter2015).arg(Minutes)
                         .arg(QString(data.left(16).toHex(' '))));

    QDate baseDate(2015, 1, 1);
    QDate blockDate = baseDate.addDays(DaysAfter2015);
    QTime baseTime(0, 0, 0);
    QTime blockTime = baseTime.addSecs(Minutes * 60);
    QTime pointTime = blockTime.addSecs(60);
    QDateTime pointDateTime(blockDate, pointTime);

    // --- Парсинг записей данных ---
    for (int i = 0; i <= data.size() - 6; i += 6) {
        uint8_t flags = static_cast<uint8_t>(data[i]) >> 4;
        bool flag1 = flags & 0x01;  // Запись данных
        bool flag2 = flags & 0x02;  // Служебная запись
        bool flag3 = flags & 0x04;

        // служебные записи пропускаются, а не переинтерпретируются как временная метка
        if (flag2 || flag3) {
            continue;
        }

        if (!flag1) {
            continue;
        }

        Data::LogPoint point;
        point.interpolated = false;
        point.invalid = false;

        // Извлечение битовых полей из 6-байтовой записи
        uint8_t bitPos = 4;  // Начинаем после флагов (4 бита)
        // is the device controlling temperature/humidity ranges?
        // UNUSED, checking the control status is moved to the serial manager class
        bool rangeControl = selectBits(const_cast<QByteArray&>(data), bitPos, 1, i);
        bitPos++;

        // Биты 5-15: внешняя температура (11 бит)
        int16_t tempOutRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 11, i);

        // Обработка отрицательных значений
        if (tempOutRaw > 1023) {
            tempOutRaw |= 0xF800;  // Устанавливаем старшие 5 бит для отрицательного числа
        }

        // Биты 16-25: внешняя влажность (10 бит)
        uint16_t humidOutRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 10, i);

        // Биты 26-36: внутренняя температура (11 бит)
        int16_t tempInRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 11, i);

        if (tempInRaw > 1023) {
            tempInRaw |= 0xF800;
        }

        // Биты 37-46: внутренняя влажность (10 бит)
        uint16_t humidInRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 10, i);

        // Заполнение структуры
        point.tempCOut = static_cast<float>(tempOutRaw) / 10.0f;
        point.humidityOut = static_cast<float>(humidOutRaw) / 10.0f;
        point.tempCIn = static_cast<float>(tempInRaw) / 10.0f;
        point.humidityIn = static_cast<float>(humidInRaw) / 10.0f;
        point.amount = 1;  // Одна запись

        // Временная метка
        point.timestamp = static_cast<quint64>(pointDateTime.toSecsSinceEpoch());

        result.append(point);

        // Следующая точка будет через 60 секунд
        pointDateTime = pointDateTime.addSecs(60);
    }

    return result;
}

uint32_t Protocol102::parseLogSize(const QByteArray &data) const
{
    if (data.size() >= 4) {
        return static_cast<uint8_t>(data[0]) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 8) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[3])) << 24);
    }
    return 0;
}

QByteArray Protocol102::buildReadInspectionCommand() const
{
    return buildCommand(getReadInspectionCommand(), 0, 0);
}

QByteArray Protocol102::buildWriteInspectionCommand(uint8_t shift) const
{
    return buildCommand(getWriteInspectionCommand(), 0, getInspectionEepromStart() + shift);
}

QVector<std::pair<qint64, qint64>> Protocol102::parseInspectionDateTime(const QByteArray& data, qint64 startTime)
{
    QString year = QString::number(bcdToByte(data[28]))
                 + QString::number(bcdToByte(data[29])); // millenia + decades and years, e.g. 2000 + 26
    QString month = QString::number(bcdToByte(data[30]));
    QString day = QString::number(bcdToByte(data[31]));
    QDate InspectionDate(year.toInt(), month.toInt(), day.toInt());
    if(!InspectionDate.isValid() || InspectionDate.isNull())
        return {};
    return {};
}

QByteArray Protocol102::buildReadInspectionSizeCommand() const
{
    return buildCommand(getReadInspectionSizeCommand(), 0, 0);
}

int Protocol102::parseInspectionSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QString Protocol102::parseFirmwareVersion(const QByteArray &data) const
{
    QString version;
    for (char c : data) {
        version += QString::number(static_cast<uint8_t>(c));
    }
    return version;
}

QString Protocol102::parseSerialNumber(const QByteArray &data) const
{
    if (data.size() < 16) {
        qWarning() << "Protocol102::parseSerialNumber: data too short" << data.size();
        return QString();
    }
    QString sn;
    for (int i = 10; i <= 15; ++i) {
        sn += QString::number(static_cast<uint8_t>(data[i]));
    }
    return sn;
}

int Protocol102::parseTimezone(const QByteArray &data) const
{
    Q_UNUSED(data)
    return 0;
}

QByteArray Protocol102::encodeTimezone(int timezone) const
{
    Q_UNUSED(timezone)
    return QByteArray();
}

std::pair<QDateTime, QDateTime> Protocol102::parseLogStartEndTime(const QByteArray& data)
{
    Q_UNUSED(data)
    // auto unpackDateTime = [](quint32 pd) -> QDateTime {
    //     int day   =  pd        & 0x1F;
    //     int month = (pd >> 5)  & 0x0F;
    //     int year  = (pd >> 9)  & 0x7F;
    //     int hour  = (pd >> 16) & 0x1F;
    //     int min   = (pd >> 21) & 0x3F;
    //     return QDateTime(QDate(2000 + year, month, day), QTime(hour, min));
    // };

    // auto readAndDecode = [&](int baseOffset) -> QDateTime {
    //     QByteArray raw = data;
    //     std::swap(raw[0], raw[1]);
    //     std::swap(raw[2], raw[3]);

    //     quint32 packed = qFromLittleEndian<quint32>(
    //         reinterpret_cast<const quint8*>(raw.constData()));
    //     return unpackDateTime(packed);
    // };

    // auto startDt = readAndDecode(4);
    // auto endDt   = readAndDecode(8);
    // Logger::logInfo(QString("Log start from device: %1").arg(startDt.toString()));
    // Logger::logInfo(QString("Log end from device: %1").arg(endDt.toString()));
    // return {startDt, endDt};
    return {};
}

QByteArray Protocol102::buildControlRangeReadCommand() const
{
    return buildCommand(getReadControlRangeCommand(), getControlRangeEepromLength(), getControlRangeEepromStart());
}

std::pair<int, int> Protocol102::parseControlRange(Sensors::ReadingType type,
                                                   const QByteArray &data) const
{
    // Запись архива: минимум 6 байт
    if (data.size() < 6) {
        qWarning() << "Protocol102::parseControlRange: need 6 bytes, got" << data.size();
        return {0, 0};
    }

    // Получаем флаги и проверяем, что это служебная запись
    const uint8_t flags = static_cast<uint8_t>(data[0]) >> 4;
    if (flags != 0x2 && flags != 0x3) {
        qWarning() << "Protocol102::parseControlRange: not a service record, flags="
                   << Qt::hex << flags;
        return {0, 0};
    }

    // Парсим 16-битное слово R из записи (как в ExportServiceAndDataPoints)
    uint8_t startBit = 4;
    const uint16_t cntrl = selectBits(data, startBit, 1, 0);  // бит контроля
    const uint16_t R     = selectBits(data, startBit, 16, 0); // само слово

    Q_UNUSED(cntrl);

    // Для 102: младшие 4 бита — температура, старшие 4 — влажность
    const uint8_t tempMask  = R & 0x0F;
    const uint8_t humidMask = (R >> 4) & 0x0F;

    qDebug() << "Protocol102: R=" << Qt::hex << R
             << "tempMask=" << Qt::hex << tempMask
             << "humidMask=" << Qt::hex << humidMask;

    static const int8_t tempBounds[]  = {2, 8, 15, 25, 30};
    static const uint8_t humidBounds[] = {20, 30, 50, 65, 80};

    if (type == Sensors::TemperatureIn || type == Sensors::TemperatureOut) {
        int8_t lo = 0, hi = 0;
        bool found = false;
        for (int b = 0; b < 4; ++b) {
            if (tempMask & (1 << b)) {
                if (!found) { lo = tempBounds[b]; found = true; }
                hi = tempBounds[b + 1];
            }
        }
        qDebug() << "Protocol102 temperature range:" << lo << ".." << hi;
        return {lo, hi};
    }
    else if (type == Sensors::HumidityIn || type == Sensors::HumidityOut) {
        uint8_t lo = 0, hi = 0;
        bool found = false;
        for (int b = 0; b < 4; ++b) {
            if (humidMask & (1 << b)) {
                if (!found) { lo = humidBounds[b]; found = true; }
                hi = humidBounds[b + 1];
            }
        }
        qDebug() << "Protocol102 humidity range:" << lo << ".." << hi;
        return {lo, hi};
    }

    qWarning() << "Protocol102::parseControlRange: unknown sensor type";
    return {0, 0};
}

QByteArray Protocol102::buildControlRangeCommands(int lower, int upper, int shift) const
{
    Q_UNUSED(lower)
    Q_UNUSED(shift)
    return QByteArray();
}

QByteArray Protocol102::buildSaveSettingsCommand() const
{
    return buildCommand(getSaveSettingsCommand(), 0x00, 0x00);
}

float Protocol102::parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const
{
    float result = 0;
    if (data.size() < 8)
        return 0;
    switch(type) {
    case Sensors::TemperatureIn:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[0]) << 8)
                  | static_cast<uint8_t>(data[1])) / 10.0;
        break;
    case Sensors::TemperatureOut:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[2]) << 8)
                  | static_cast<uint8_t>(data[3])) / 10.0;
        break;
    case Sensors::HumidityIn:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[4]) << 8)
                  | static_cast<uint8_t>(data[5])) / 10.0;
        break;
    case Sensors::HumidityOut:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[6]) << 8)
                  | static_cast<uint8_t>(data[7])) / 10.0;
        break;    case Sensors::Flags:
        break;
    }
    return result;
}

uint8_t Protocol102::getControlFlagsEeprom() const
{
    // Was 0x18 -- FSTool's read (readFlashAddr(0x0A, 0x02, 0x18, 2)) fetches 2 bytes
    // starting there but deliberately only uses receivedData[1] (i.e. the byte at
    // 0x19) as the actual mask, and its write (writeToFlashByte) targets 0x19
    // directly. Both of FSTool's paths agree the real control-range-flags byte is
    // 0x19; 0x18 is something else it explicitly discards. No protocol
    // documentation exists to confirm this beyond that cross-reference.
    return 0x19;
}

uint8_t Protocol102::getControlFlagsEepromLength() const
{
    return 1;
}

uint8_t Protocol102::parseControlFlags(const QByteArray &data) const
{
    if (data.isEmpty()) {
        qWarning() << "Protocol102::parseControlFlags: empty data";
        return 0;
    }
    return static_cast<uint8_t>(data[0]);
}

QByteArray Protocol102::buildSetControlFlagsCommand(uint8_t flags) const
{
    return buildWriteEepromCommand(flags, getControlFlagsEeprom());
}

std::map<Sensors::ReadingType, std::pair<int, int>> Protocol102::decodeControlFlags(uint8_t flags) const
{
    // Inverse of rangesToFlags(): that function sets bit i (temperature) / bit i+4
    // (humidity) whenever the written range covers boundary[i]..boundary[i+1].
    // Decoding walks the same boundary tables and reconstructs the lowest/highest
    // covered edge -- this is what feeds DeviceStatus's control-range values (and
    // from there, the DevicePage sliders/combo) for 102, which reads control ranges
    // as a single raw flags byte rather than per-sensor bounds directly (unlike
    // 212/si3k). Without this, nothing ever turned the flags byte read from the
    // device back into actual TemperatureIn/HumidityIn bounds.
    static const uint8_t tempBoundaries[] = {0, 2, 8, 15, 25, 30};
    static const uint8_t humidBoundaries[] = {0, 20, 30, 50, 65, 80};

    std::map<Sensors::ReadingType, std::pair<int, int>> result;

    const uint8_t tempMask = flags & 0x0F;
    if (tempMask != 0) {
        int lower = -1, upper = -1;
        for (int i = 0; i < 4; ++i) {
            if (tempMask & (1 << i)) {
                if (lower < 0) lower = tempBoundaries[i];
                upper = tempBoundaries[i + 1];
            }
        }
        result[Sensors::TemperatureIn] = {lower, upper};
    }

    const uint8_t humidMask = (flags >> 4) & 0x0F;
    if (humidMask != 0) {
        int lower = -1, upper = -1;
        for (int i = 0; i < 4; ++i) {
            if (humidMask & (1 << i)) {
                if (lower < 0) lower = humidBoundaries[i];
                upper = humidBoundaries[i + 1];
            }
        }
        result[Sensors::HumidityIn] = {lower, upper};
    }

    return result;
}

bool Protocol102::hasControlRange(Sensors::ReadingType range)
{
    // 102's single flags byte carries BOTH a temperature nibble and a humidity
    // nibble (see rangesToFlags()/decodeControlFlags(); FSTool reads/writes it the
    // same way). Humidity was missing here, so SerialManager::writeControlRange()
    // silently dropped every humidity range for 102 -- the user could drag the
    // humidity slider, press "Записать настройки", get a success popup, and the
    // device's humidity control stayed untouched (customer complaint R7).
    if (range == Sensors::TemperatureIn || range == Sensors::TemperatureOut
        || range == Sensors::HumidityIn || range == Sensors::HumidityOut)
        return true;
    return false;
}

QByteArray Protocol102::buildWriteControlSettingsCommand(
    const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const
{
    uint8_t flags = rangesToFlags(ranges);

    QByteArray commands;
    commands.append(buildSetControlFlagsCommand(flags));
    commands.append(buildSaveSettingsCommand());

    return commands;
}

QByteArray Protocol102::buildSetBaudRateCommand(uint32_t baud)
{
    if(baud < 9600 || baud > 115200)
        return QByteArray();
    int q = baud / 100;
    uint8_t arg1 = static_cast<uint8_t>(q / 100);
    uint8_t arg2 = static_cast<uint8_t>(q % 100);
    return buildCommand(230, arg1, arg2);
}

QByteArray Protocol102::buildResetBaudRateCommand() {
    // Used to send command byte 0x3C, a distinct command from the set-baud command's
    // 230 -- confirmed against real hardware logs to never be acknowledged (every
    // reset attempt across multiple real sessions came back "no response"/"rejected",
    // while switching TO 115200 via command 230 succeeded every time). FSTool's
    // reference implementation has no separate reset command either -- it reuses the
    // same 230 command for both directions, just with 9600 encoded in the data bytes
    // instead of 115200. Matching that here, reusing the command already proven to
    // work on this device.
    return buildSetBaudRateCommand(9600);
}

bool Protocol102::parseBaudRateResponse(const QByteArray& data)
{
    if(data.contains(static_cast<char>(230)))
        return true;
    return false;
}

bool Protocol102::parseResetBaudRateResponse(const QByteArray& data)
{
    // buildResetBaudRateCommand() now reuses command 230, same ack byte as the
    // set-baud-rate command.
    return parseBaudRateResponse(data);
}

uint8_t Protocol102::rangesToFlags(
    const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const
{
    const uint8_t tempBoundaries[] = {0, 2, 8, 15, 25, 30};
    const uint8_t humidBoundaries[] = {0, 20, 30, 50, 65, 80};

    uint8_t flags = 0;

    auto tempIt = ranges.find(Sensors::TemperatureIn);
    if (tempIt != ranges.end()) {
        int lower = tempIt->second.first;
        int upper = tempIt->second.second;

        for (int i = 0; i < 4; ++i) {
            if (lower <= tempBoundaries[i] && upper >= tempBoundaries[i + 1]) {
                flags |= (1 << i);
            }
        }
    }

    auto humidIt = ranges.find(Sensors::HumidityIn);
    if (humidIt != ranges.end()) {
        int lower = humidIt->second.first;
        int upper = humidIt->second.second;

        for (int i = 0; i < 4; ++i) {
            if (lower <= humidBoundaries[i] && upper >= humidBoundaries[i + 1]) {
                flags |= (1 << (i + 4));
            }
        }
    }

    Logger::logInfo(QString("Protocol102: converted ranges to flags 0x%1").arg(flags, 2, 16, QChar('0')));
    return flags;
}

bool Protocol102::supportsControlFlags() const
{
    return true;
}

bool Protocol102::supportsControlRanges() const
{
    return true;
}

uint8_t Protocol102::bcdToByte(uint8_t value)
{
    uint8_t higher = (value >> 4) & 0x0F;
    uint8_t lower = value & 0x0F;
    return higher * 10 + lower;
}

uint8_t Protocol102::byteToBcd(uint8_t value)
{
    uint8_t bcdhigh = 0;
    while (value >= 10) {
        bcdhigh++;
        value -= 10;
    }
    return static_cast<uint8_t>(static_cast<uint8_t>(bcdhigh << 4) | value);
}

QByteArray Protocol102::buildReadStateCommand() const
{
    return QByteArray();
}

QByteArray Protocol102::buildReadPreStateCommand() const
{
    return QByteArray();
}

uint8_t Protocol102::parseDeviceState(const QByteArray& data)
{
    Q_UNUSED(data)
    return 10;
}

uint8_t Protocol102::parseDevicePrevState(const QByteArray& data)
{
    Q_UNUSED(data)
    return 10;
}