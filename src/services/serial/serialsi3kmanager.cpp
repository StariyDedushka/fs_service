#include "serialsi3kmanager.h"

#include <QDebug>//for debug
#include <QtEndian>


SerialSi3kManager::SerialSi3kManager(IInfoStorage* storage)
    : serial(new QSerialPort(this))
    , storage(storage)
{
    initComPort();
    connect(serial, &QSerialPort::errorOccurred,
            this, &SerialSi3kManager::handlePortError);

};


SerialSi3kManager::~SerialSi3kManager()
{
    if(serial->isOpen()) {
        serial->clear();
        serial->close();
    }
    QCoreApplication::processEvents();
    delete serial;
};

void SerialSi3kManager::handlePortError(QSerialPort::SerialPortError error) {
    // Logger::logError(QString::number(static_cast<int>(error)).toStdString());
}


void SerialSi3kManager::writeControlRange() {
    std::array<int16_t, 2> range {
<<<<<<< HEAD
        static_cast<int16_t>(storage->getControlRangeLower("temperature")),
        static_cast<int16_t>(storage->getControlRangeUpper("temperature"))
=======
        // temp data is stored in decidegress celsius
        static_cast<int16_t>(storage->getControlRangeLower("temperature") * 10),
        static_cast<int16_t>(storage->getControlRangeUpper("temperature") * 10)
>>>>>>> dev1
    };

    const auto* bytes = reinterpret_cast<const uint8_t*>(range.data());

<<<<<<< HEAD
    for (int i = 0; i < 4; i++)
        sendCommand(createCommand(8, bytes[i ^ 1], EEPROM_RANGES_SHIFT + i));
}

void SerialSi3kManager::writeStartDelay() {
    quint32 delay = storage->getStartDelay();
    quint32 shift = EEPROM_DELAY_SHIFT;

    Logger::logInfo(QString("=== writeStartDelay called ===").toStdString());
    Logger::logInfo(QString("delay = %1 (0x%2), shift = %3 (0x%4)")
                        .arg(delay)
                        .arg(delay, 0, 16)
                        .arg(shift)
                        .arg(shift, 0, 16)
                        .toStdString());

    QByteArray command = createCommand(8, delay, shift);

    // Подробный вывод команды
    Logger::logInfo(QString("Command bytes (%1 bytes):").arg(command.size()).toStdString());
    for(int i = 0; i < command.size(); i++) {
        Logger::logInfo(QString("  [%1] = 0x%2 (%3)")
                            .arg(i)
                            .arg((quint8)command[i], 2, 16, QChar('0'))
                            .arg((quint8)command[i])
                            .toStdString());
    }

    Logger::logInfo(QString("Command hex: %1").arg(QString(command.toHex(' '))).toStdString());

    sendCommand(command);
    Logger::logInfo(QString("Wrote measurement start delay to EEPROM: %1").arg(delay).toStdString());
}

void SerialSi3kManager::readMeasureInterval() {
    QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_INTERVAL_SHIFT));
    storage->setMeasureInterval(static_cast<uint8_t>(response[0]));

}

void SerialSi3kManager::readStartDelay() {
    QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_DELAY_SHIFT));
    storage->setStartDelay(static_cast<uint8_t>(response[0]));
=======
    // 2 byte offset since the read function reads 2 bytes per value
    for (int i = 0; i < 4; ++i) {
        sendCommand(createCommand(8, bytes[i ^ 1], EEPROM_RANGES_SHIFT + 2 + i));
    }
}

void SerialSi3kManager::readMeasureInterval() {
    QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_INTERVAL_SHIFT));
    storage->setMeasureInterval(static_cast<uint8_t>(response[0]));
    emit intervalReadFinished();

}

void SerialSi3kManager::writeStartDelay() {
    Logger::logInfo("=== writeStartDelay ENTERED ===");
    Logger::logInfo(QString("Stack: called from writeAllSettings or elsewhere").toStdString());
    quint32 delay = storage->getStartDelay();
    uint8_t delayByte = delay & 0xFF;
    sendCommand(createCommand(8, delayByte, EEPROM_DELAY_SHIFT));
    Logger::logInfo("=== writeStartDelay SENT ===");
}

void SerialSi3kManager::readStartDelay() {
    QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_DELAY_SHIFT));
    storage->setStartDelay(static_cast<uint8_t>(response[0]));
    emit startDelayReadFinished();
>>>>>>> dev1

}

void SerialSi3kManager::writeMeasureInterval() {
    sendCommand(createCommand(8, storage->getMeasureInterval() & 0xFF, EEPROM_INTERVAL_SHIFT));
    Logger::logInfo(QString("Wrote measurement interval value to EEPROM: %1")
                            .arg(storage->getMeasureInterval())
                            .toStdString());
}

void SerialSi3kManager::writeAcceptableViolationTime() {

}

void SerialSi3kManager::readMeasureInterval() {
    QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_INTERVAL_SHIFT));
    storage->setMeasureInterval(static_cast<uint8_t>(response[0]));
    emit measureIntervalReadFinished();

}

void SerialSi3kManager::readDelay() {
    QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_DELAY_SHIFT));
    storage->setStartDelay(static_cast<uint8_t>(response[0]));
    emit startDelayReadFinished();

}

void SerialSi3kManager::readTempRanges() {
    constexpr int RANGE_COUNT = 6;
    constexpr int BYTES_PER_RANGE = 2;
    constexpr int TOTAL_BYTES = RANGE_COUNT * BYTES_PER_RANGE;

    QByteArray buf;
    buf.reserve(TOTAL_BYTES);

    for (int i = 0; i < TOTAL_BYTES; i++) {
        QByteArray response = sendCommandAndWait(createCommand(7, 0, EEPROM_RANGES_SHIFT + i), 80, 6000);
        if (response.isEmpty()) {
            Logger::logError("Failed to read temperature range byte " + std::to_string(i));
            return;
        }
        buf.append(response);
    }

    int lowerLimit = 0;
    int upperLimit = 0;

    for (int i = 0; i < RANGE_COUNT; i++) {
        qint16 value = static_cast<qint16>((static_cast<quint8>(buf[i * 2]) << 8) | static_cast<quint8>(buf[i * 2 + 1]));
        if (i == 1) lowerLimit = value / 10;
        if (i == 2) upperLimit = value / 10;
    }

    storage->setControlRange("temperature", lowerLimit, upperLimit);
    emit controlRangeReadFinished("temperature", lowerLimit, upperLimit);
    Logger::logInfo(QString("Control ranges: min %1; max %2").arg(lowerLimit).arg(upperLimit).toStdString());
}

void SerialSi3kManager::readTimezone() {

    QByteArray timezoneBytes;
    for(int i = 0; i <= 5; i++) {
        timezoneBytes  = sendCommandAndWait(createCommand(7, 0, EEPROM_TIMEZONE_SHIFT + i)); // читаем память в области с часовым поясом
    }
    Logger::logInfo(QString("Set timezone in storage: %1").arg(timezoneBytes.toUInt()).toStdString());
    storage->setTimezone(timezoneBytes.toUInt());
    emit timezoneReadFinished();
}

int SerialSi3kManager::readInspectionsSize() {
    QByteArray response = sendCommandAndWait(createCommand(58, 0, 0));
    if(response.size() == 0) {
        Logger::logError("No inspections data received");
        return -1;
    }
    uint inspectionsSize = static_cast<uint>(response[0]);
    if(inspectionsSize == 0) {
        Logger::logError("Received empty inspections data");
        return -1;
    }

    Logger::logInfo(QString("Returned SI-3K's inspections size: %1").arg(inspectionsSize).toStdString());
    return inspectionsSize;
}

void SerialSi3kManager::readInspections() {
    int size = readInspectionsSize();
    if(size > 0) {
        QByteArray inspectionsBuffer = sendCommandAndWait((createCommand(59, 0, 0)));
        inspectionsBuffer.resize(100);
        Logger::logInfo(QString("ReceivedData.size() = %1").arg(responseBuffer.size()).toStdString());
        for(int i = 0; i < size; i++) {
            for(int j = 0; j <= 4; j++)
                if(responseBuffer.size() != 0)
                    inspectionsBuffer[i * 5 + j] = responseBuffer[i];
            // swapping bytes
            std::swap(inspectionsBuffer[i * 5 + 1], inspectionsBuffer[i * 5 + 2]);
            std::swap(inspectionsBuffer[i * 5 + 3], inspectionsBuffer[i * 5 + 4]);
        }
    }
    emit inspectionsReadFinished();
}

void SerialSi3kManager::readLogs() {
    emit logsReadStarted();
    QByteArray logBuffer = sendCommandAndWait(createCommand(56, 0, 0), 70, 30000);
    if(logBuffer.size() == 0) {
        Logger::logWarning("Received log data is empty");
        return;
    }

    dumpLogs(decodeLogOffset(logBuffer, 1));
    dumpLogsBinary(logBuffer);

    emit logDataReady(decodeLogOffset(logBuffer, 1));
    emit logsReadFinished();
}

std::pair<QDateTime, QDateTime> SerialSi3kManager::readLogStartEndTime()
{
    auto unpackDateTime = [](quint32 pd) -> QDateTime {
        int day   =  pd        & 0x1F;
        int month = (pd >> 5)  & 0x0F;
        int year  = (pd >> 9)  & 0x7F;
        int hour  = (pd >> 16) & 0x1F;
        int min   = (pd >> 21) & 0x3F;
        return QDateTime(QDate(2000 + year, month, day), QTime(hour, min));
    };

    auto readAndDecode = [&](int baseOffset) -> QDateTime {
        QByteArray raw;
        raw.reserve(4);
        for (int i = 0; i < 4; ++i)
            raw.append(sendCommandAndWait(createCommand(7, 0, EEPROM_SN_SHIFT + baseOffset + i)));

        std::swap(raw[0], raw[1]);
        std::swap(raw[2], raw[3]);

        quint32 packed = qFromLittleEndian<quint32>(
            reinterpret_cast<const quint8*>(raw.constData())
            );
        return unpackDateTime(packed);
    };
    return std::make_pair<QDateTime, QDateTime>(readAndDecode(4), readAndDecode(8));
}


std::optional<quint32> SerialSi3kManager::getLogSize() {
    const QByteArray& b = sendCommandAndWait(createCommand(55, 0, 0));
    if (b.size() >= 1 && (quint8)b[0] == 0xFC) return std::nullopt;
    quint32 size = quint8(b[0]) |
                   (quint32(quint8(b[1])) << 8) |
                   (quint32(quint8(b[2])) << 16) |
                   (quint32(quint8(b[3])) << 24);
    return size;
}


Data::LogPoint SerialSi3kManager::decodeRecord(quint8 b0, quint8 b1) {
    quint16 raw = quint16(b0) | (quint16(b1) << 8);
    quint8 amount = (raw >> 12) & 0xF;
    quint16 tbits = (raw & 0x07FF);
    qint16 tempDeci;
    if (tbits & 0x400)
        tempDeci = qint16(tbits | 0xF800);
    else
        tempDeci = qint16(tbits);
    Data::LogPoint p;
    p.tempC = tempDeci / 10.0f;
    p.amount = amount;
    if(p.tempC > storage->getControlRangeLower("temperature") && p.tempC < storage->getControlRangeUpper("temperature"))
        p.outofbounds = false;
    else
        p.outofbounds = true;
    return p;
}


QVector<Data::LogPoint> SerialSi3kManager::decodeLogOffset(const QByteArray& raw, int byteOffset) {
    QVector<Data::LogPoint> out;
    auto start = readLogStartEndTime().first;
    if (byteOffset < 0 || byteOffset > 1) return out;
    const int m = ((raw.size() - byteOffset) / 2);

    // В памяти контроллера хранится количество дубликатов точек в виде числа 0..15.
    // В данном случае дублируем точки в датасете если количество не нулевое
    // Даем время каждой точке с помощью одного счетчика с отсчетом от времени начала записи start
    int k = 0;
    for (int i = 0; i < m; ++i) {
        quint8 b0 = quint8(raw[byteOffset + 2*i]);
        quint8 b1 = quint8(raw[byteOffset + 2*i + 1]);
        Data::LogPoint record = decodeRecord(b0, b1);
        int total = qMax(1, (int)record.amount);
        for(int j = 0; j < total; j++) {
            record.timestamp = start.toSecsSinceEpoch() + 60 * k * storage->getMeasureInterval();
            out.push_back(record);
            ++k;
        }
    }
    return out;
}

int SerialSi3kManager::scoreRecords(const QVector<Data::LogPoint>& v) {
    int ok = 0;
    for (const auto& p : v) {
        bool tempOk = (p.tempC > -40.0f && p.tempC < 50.0f);
        bool amtOk = (p.amount <= 15);
        if (tempOk && amtOk) ++ok;
    }
    return ok;
}

QVector<Data::LogPoint> SerialSi3kManager::decodeWithAutoAlign(const QByteArray& raw, int chosenOffset) {
    auto r0 = decodeLogOffset(raw, 0);
    auto r1 = decodeLogOffset(raw, 1);
    int s0 = scoreRecords(r0);
    int s1 = scoreRecords(r1);
    // if (chosenOffset) *chosenOffset = (s1 > s0) ? 1 : 0;
    return (s1 > s0) ? r1 : r0;
}

void SerialSi3kManager::dumpLogs(const QVector<Data::LogPoint>& data) {
    QFile file("logs_dump.txt");
    if(file.open(QIODevice::WriteOnly)) {
        QTextStream stream(&file);
        for(int i = 0; i < data.size() - 1; i++) {
            stream << data.at(i).tempC << ' ' << data.at(i).amount << '\n';
        }
        file.close();
    }
}

void SerialSi3kManager::dumpLogsBinary(const QByteArray& data) {
    QFile file("logs_dump.bin");
    if(file.open(QIODevice::WriteOnly)) {
        QTextStream stream(&file);
        for(int i = 0; i < data.size() - 1; i++) {
            stream << data.at(i) << data.at(i+1) << " ";
        }
        file.close();
    }
}
//This function is asking "Who are you?" the connected device
//array hex commands for building request "Who are you?", command 57.
/*
#0      0xF0            - to flash interrupt, ignored at MCU side
#1      0xEA,0xE5       - header
#2      comd            - command
#3      data0           - actual temperature in milliCelsius, MSB
#4      data1           - actual temperature in milliCelsius, LSB
#5      cs              - control sum = sum of bytes 1..4
*/

void SerialSi3kManager::writeAllSettings() {
    if(storage) {
        writeDateTime();
        writeControlRange();
        writeMeasureInterval();
        writeStartDelay();
        return;
    } else {
        Logger::logWarning("Couldn't write settings to SI-3K: no storage defined");
    }

    Logger::logInfo("Wrote all settings to SI-3K");
}

bool SerialSi3kManager::askSerialPort()
{
  if(serial->isOpen()){

      Logger::logInfo("Current open port is " + serial->portName().toStdString());
    // asking si3k
    QByteArray response = sendCommandAndWait(createCommand(57, 0x00, 0x00));

    if(response.size() >= 2) {
        QString deviceName;
        quint8 byte1 = static_cast<quint8>(response[0]);
        quint8 byte2 = static_cast<quint8>(response[1]);
        QByteArray deviceInfo;
        deviceInfo.append(static_cast<char>(0));
        // storage->setDeviceInfo(deviceInfo);
        deviceName = QString("%1%2").arg(byte1).arg(byte2);

        Logger::logInfo("Received handshake data: " + QString::number(responseBuffer.size()).toStdString()
                        + " bytes: " + responseBuffer.toStdString());

        storage->setModelDevice("si3k");
        Logger::logInfo("Received device name is " + deviceName.toStdString());

        if(deviceName != DEV_SI3K){
            Logger::logWarning(serial->portName().toStdString() + " received no valid answer");
            closeSerialPort();
            return false;

         } else {
            Logger::logInfo(serial->portName().toStdString() + " connected device " + deviceName.toStdString());
            QString portName = serial->portName();
            QString numberPort = "";

            for(int chr = 3; chr < portName.size(); ++chr)
                numberPort += portName[chr];

            return true;
        }
    } else {
        Logger::logError("Handshake data size is invalid");
        closeSerialPort();
        return false;
    }
  } else {
      Logger::logError("Serial port is not open");
      return false;
    }
}

void SerialSi3kManager::initComPort() {

    serial->setBaudRate(QSerialPort::Baud9600);
    serial->setDataBits(QSerialPort::Data8);
    serial->setParity(QSerialPort::NoParity);
    serial->setStopBits(QSerialPort::TwoStop);
    serial->setFlowControl(QSerialPort::NoFlowControl);
    Logger::logInfo("Initialized a COM port");
}


bool SerialSi3kManager::auto_search_com_ports() {
    for (const QSerialPortInfo &p : QSerialPortInfo::availablePorts()) {
        serial->setPortName(p.portName());
<<<<<<< HEAD
        Logger::logInfo("Found port " + serial->portName().toStdString());
        if (serial->open(QIODevice::ReadWrite)) {
            if (askSerialPort()) {
                qDebug() << "emitting deviceFound, thread:" << QThread::currentThread();
=======
        // Logger::logInfo("Found port " + serial->portName().toStdString());
        if (serial->open(QIODevice::ReadWrite)) {
            if (askSerialPort()) {
                qDebug() << "Emitting deviceFound, thread:" << QThread::currentThread();
>>>>>>> dev1
                emit deviceFound("si3k");
                QCoreApplication::sendPostedEvents();
                QCoreApplication::processEvents();
                if (!dataDownloaded) {
                    dataDownloaded = true;
                }
                return true;
            }
        }
    }
    emit failedToConnect();
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    Logger::logWarning("No devices in the system responded with a valid answer during COM search"
                       " or no valid ports were found");
    serial->close();
    return false;
};

//connect button on manual connection section
void SerialSi3kManager::manualPortConnect(){
  if (serial->open(QIODevice::ReadWrite)) {
      if(askSerialPort()){
          Logger::logInfo("Succesfully manually connected to port " + getPortName().toStdString());
          updateData();
        }
      else{
          Logger::logWarning("Manually chosen port is not responding");
        }
    }
  Logger::logError("Chosen port is not open");
};

void SerialSi3kManager::closeSerialPort() {
    if (serial->isOpen()) {
        // Отключаем нотификацию о готовности чтения
        disconnect(serial, &QSerialPort::readyRead, this, nullptr);
        disconnect(serial, &QSerialPort::errorOccurred, this, nullptr);

        // Очищаем буферы
        serial->clear(QSerialPort::AllDirections);

        // Закрываем порт
        serial->close();

        Logger::logInfo(serial->portName().toStdString() + " was closed");
        emit deviceDisconnected("si3k");
        dataDownloaded = false;
    }
}


void SerialSi3kManager::readFwVersion() {
    QByteArray bytes;
    for (int i = 0; i < 3; ++i) {
        QByteArray b = sendCommandAndWait(createCommand(7, 0, EEPROM_FW_SHIFT + i));
        if (b.isEmpty()) {
            Logger::logError("Failed to read FW version byte " + std::to_string(i));
            return;
        }
        bytes.append(b);
    }

    QString version = QString("fsm-%1.%2.%3")
                          .arg(static_cast<quint8>(bytes[0]), 2, 10, QChar('0'))
                          .arg(static_cast<quint8>(bytes[1]), 2, 10, QChar('0'))
                          .arg(static_cast<quint8>(bytes[2]), 2, 10, QChar('0'));

    storage->setFwVersion(version);
    emit fwVersionReadFinished(version);
    Logger::logInfo(QString("Firmware version: %1").arg(version).toStdString());
}

void SerialSi3kManager::readSerialNumber(){
    QByteArray snBytes;
    snBytes.resize(4);
    for(int i = 0; i < 4; i++) {
        snBytes[3 - i] = sendCommandAndWait(createCommand(7, 0, EEPROM_SN_SHIFT + i))[0];
    }
    quint32 snNum = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar*>(snBytes.constData()));
    QString sn = QString::number(snNum);
    QMetaObject::invokeMethod(storage, [this, sn]() {
        storage->setSn(sn);
    }, Qt::QueuedConnection);
    emit snReadFinished(sn);
    Logger::logInfo(QString("Serial number read: %1").arg(sn).toStdString());
}

QByteArray SerialSi3kManager::createCommand(uint8_t cmd, uint8_t data_1, uint8_t data_2) {
    QByteArray cmd_arr;
<<<<<<< HEAD
<<<<<<< HEAD
    cmd_arr.resize(9);
    cmd_arr[0] = 0xF0;
    cmd_arr[1] = 0x00;
    cmd_arr[2] = 0x00;
    cmd_arr[3] = 0xEA;
    cmd_arr[4] = 0xE5;
    cmd_arr[5] = cmd;
    cmd_arr[6] = data_1;
    cmd_arr[7] = data_2;
    cmd_arr[8] = (cmd + data_1 + data_2) & 0xFF;
=======
    cmd_arr.resize(7);  // Возвращаемся к 7 байтам, как в рабочем варианте

    // Явное приведение к unsigned char для гарантии
=======
    cmd_arr.resize(7);

>>>>>>> dev1
    unsigned char byte_cmd = static_cast<unsigned char>(cmd & 0xFF);
    unsigned char byte_data1 = static_cast<unsigned char>(data_1 & 0xFF);
    unsigned char byte_data2 = static_cast<unsigned char>(data_2 & 0xFF);

    cmd_arr[0] = static_cast<char>(0xF0);
    cmd_arr[1] = static_cast<char>(0xEA);
    cmd_arr[2] = static_cast<char>(0xE5);
    cmd_arr[3] = static_cast<char>(byte_cmd);
    cmd_arr[4] = static_cast<char>(byte_data1);
    cmd_arr[5] = static_cast<char>(byte_data2);

    // Контрольная сумма как в рабочем варианте
    unsigned char checksum = byte_cmd + byte_data1 + byte_data2;
    cmd_arr[6] = static_cast<char>(checksum);
<<<<<<< HEAD

    // Логирование для сравнения
    Logger::logInfo(QString("cmd_arr hex: %1").arg(QString(cmd_arr.toHex())).toStdString());
    Logger::logInfo(QString("Values: cmd=%1 (0x%2), data1=%3 (0x%4), data2=%5 (0x%6), checksum=%7 (0x%8)")
                        .arg(byte_cmd).arg(byte_cmd, 2, 16, QChar('0'))
                        .arg(byte_data1).arg(byte_data1, 2, 16, QChar('0'))
                        .arg(byte_data2).arg(byte_data2, 2, 16, QChar('0'))
                        .arg(checksum).arg(checksum, 2, 16, QChar('0'))
                        .toStdString());

>>>>>>> dev1
=======
    // Логирование для сравнения
    // Logger::logInfo(QString("cmd_arr hex: %1").arg(QString(cmd_arr.toHex())).toStdString());
    // Logger::logInfo(QString("Values: cmd=%1 (0x%2), data1=%3 (0x%4), data2=%5 (0x%6), checksum=%7 (0x%8)")
    //                     .arg(byte_cmd).arg(byte_cmd, 2, 16, QChar('0'))
    //                     .arg(byte_data1).arg(byte_data1, 2, 16, QChar('0'))
    //                     .arg(byte_data2).arg(byte_data2, 2, 16, QChar('0'))
    //                     .arg(checksum).arg(checksum, 2, 16, QChar('0'))
    //                     .toStdString());

>>>>>>> dev1
    return cmd_arr;
}

void SerialSi3kManager::updateData(){
    if (!serial->isOpen()) {
        Logger::logError("updateData: port is not open");
        return;
    }
    readMeasureInterval();
<<<<<<< HEAD
    readDelay();
=======
    readStartDelay();
>>>>>>> dev1
    readTimezone();
    readMeasureInterval();
    readStartDelay();
    readTempRanges();
    readSerialNumber();
    readFwVersion();
    readInspections();
    readLogs();
    statusUpdate(true);
};

void SerialSi3kManager::readDateTimeFromDevice(){
  if(serial->isOpen()){
      responseBuffer.clear();
      QDateTime dataTime;

      QByteArray response = sendCommandAndWait(createCommand(0x3E,0x00,0x00));

      if(response.size() == 5){
          dataTime.setTime(QTime(response[0],response[1],0));
          dataTime.setDate(QDate(2000 + response[4],response[3],response[2]));
          qDebug()<<"dataTime"<<dataTime.toString("dd.MM.yyyy hh:mm");
          storage->setDateTime(dataTime);
          repeatTimes = 0;
        }
      else{
          if(repeatTimes<10){
              qDebug()<<"Readint device date/time failed, repeat";
              Logger::logWarning("Reading divice datetime failed, repeating reading");
              ++repeatTimes;
              readDateTimeFromDevice();
            }else{
              Logger::logError("Reading device date/time failed after 10 attempts");
            }
        }
    }
};

void SerialSi3kManager::writeDateTime(){
    if(serial->isOpen()){
        QByteArray buf;
        buf.resize(5);
        QDateTime dateTime = storage->getDateTime();
        buf[0] = dateTime.date().day();
        buf[1] = dateTime.date().month();
        int year = dateTime.date().year();
        if(year >= 2000)
            year -= 2000;
        else if(year >= 1900)
            year -= 1900;
        buf[2] = year;
        buf[3] = dateTime.time().hour();
        buf[4] = dateTime.time().minute();
        for(int i = 0; i < 5; i++) {
            sendCommand(createCommand(50, buf[i], i)); // set each time value
            Logger::logInfo(QString("Sending date/time, byte %1: %2").arg(i).arg(QString::number(buf[i])).toStdString());
        }

        sendCommand(createCommand(51, 0, 0)); // apply new time settings

        QByteArray timezoneBuf;
        timezoneBuf.resize(6);
        timezoneBuf = "+03:00";
        for(int i = 0; i < 6; i++)
            sendCommand(createCommand(8, timezoneBuf[i], EEPROM_TIMEZONE_SHIFT + i));

    } else
        Logger::logError("Serial port is not open");
};

void SerialSi3kManager::statusUpdate(const bool &status){
  isConnected = status;
};

void SerialSi3kManager::setPort(const uint8_t &Nport){

    QString str = "COM" + QString::number(Nport); // windows
    // QString str = "ttyUSB" + QString::number(Nport); // linux
    Logger::logInfo("Current port name: " + str.toStdString());
    serial->setPortName(str);
};


QString SerialSi3kManager::getPortName()const{
  return serial->portName();
};

uint8_t SerialSi3kManager::getPortNumber()const{
  QString PortName = serial->portName();
  QString numberPort = "";
  for(int chr = 3;chr< serial->portName() .size();++chr){
      numberPort += PortName[chr];
    }
  return numberPort.toInt();
};

void SerialSi3kManager::sendCommand(const QByteArray& command) {
    if(!serial->isOpen()) {
        Logger::logError("Serial is closed can't send command");
        return;
    }
    qint64 written = serial->write(command);
    if (written != command.size()) {
        Logger::logError(QString("Write failed: wrote %1 of %2 bytes")
                             .arg(written).arg(command.size()).toStdString());
        return;
    }

    if (!serial->waitForBytesWritten(100)) {
        Logger::logWarning("Bytes written timeout (but data might be sent)");
    }
<<<<<<< HEAD
=======
    QThread::msleep(30);
>>>>>>> dev1
    Logger::logInfo(QString("Sent hex: %1").arg(QString(command.toHex(' '))).toStdString());
}

QByteArray SerialSi3kManager::sendCommandAndWait(const QByteArray& command,
                                                 int interPacketTimeoutMs,
                                                 int globalTimeoutMs)
{
    if (!serial->isOpen()) {
        Logger::logError("sendCommandAndWait: port is not open");
        return {};
    }

    serial->write(command);
    if (!serial->waitForBytesWritten(500))
        Logger::logWarning("Bytes written timeout");

    // Logger::logInfo(QString("Command sent. Waiting (global: %1ms, inter-packet: %2ms)")
    //                     .arg(globalTimeoutMs).arg(interPacketTimeoutMs).toStdString());

    QByteArray result;
    QDeadlineTimer deadline(globalTimeoutMs);

    int firstByteTimeout = qMin(globalTimeoutMs, (int)deadline.remainingTime());
    if (!serial->waitForReadyRead(firstByteTimeout)) {
        Logger::logWarning("No response received (global timeout)");
        return {};
    }

    // Читаем пока данные поступают с паузами не длиннее interPacketTimeoutMs
    while (!deadline.hasExpired()) {
        result.append(serial->readAll());

        int remaining = (int)deadline.remainingTime();
        int waitMs = qMin(interPacketTimeoutMs, remaining);

        if (!serial->waitForReadyRead(waitMs)) {
            // Пауза дольше inter-packet таймаута — ответ завершён
            // Logger::logInfo("Inter-packet timeout, response complete");
            break;
        }
    }

    // Дочитываем остатки буфера
    if (serial->bytesAvailable() > 0)
        result.append(serial->readAll());

    if (result.isEmpty())
        Logger::logWarning("No response received (timeout or empty)");

    return result;
}


void SerialSi3kManager::readFlashAddr(const uint8_t cmd, const uint8_t lng, const uint8_t addr, const int byteCount) {
  if (serial->isOpen()) {
      responseBuffer.clear();
      serial->clear();
      QByteArray response = sendCommandAndWait(createCommand(cmd, lng, addr));
      // wait(800);

      int retryCount = 0;
      const int maxRetries = 10; // максимальное количество попыток ожидания
      const int waitTimeMs = 1000; // время ожидания в миллисекундах

      while (responseBuffer.size() < byteCount && retryCount < maxRetries) {
          QEventLoop loop;
          connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
          QTimer::singleShot(waitTimeMs, &loop, &QEventLoop::quit);
          loop.exec();

          if (responseBuffer.size() > static_cast<int>(processBarValue)) {
              retryCount = 0; // если получены новые данные, сбрасываем счетчик попыток
            } else {
              ++retryCount; // увеличиваем счетчик при отсутствии новых данных
            }

          processBarValue = responseBuffer.size();
        }

      qDebug() << "responseBuffer total:" << responseBuffer.size();

      if (retryCount  ==  maxRetries) {
          qWarning() << "Timeout reached: data not fully received.";
        }
    }
}

//write one byte to eeprom device
void SerialSi3kManager::writeToFlashByte(const uint8_t address, const int8_t byte){
  if(serial->isOpen()){
      sendCommand(createCommand(0x08,byte,address));
    }
  if(serial->waitForBytesWritten()){
      qDebug()<<"Byte written";
    }
};


//convert bcd to byte value, 0x20(hex) = 20(dec)
uint8_t SerialSi3kManager::BcdToByte(uint8_t Value)
{
  uint8_t higher = (Value>>4)&0x0F;
  uint8_t lower = Value&0x0F;
  return higher*10 + lower;
};

//convert byte value to bcd, 20(dec) = 0x20(hex)
uint8_t SerialSi3kManager::ByteToBcd(uint8_t Value)
{
  uint8_t bcdhigh = 0;

  while (Value >=  10)
    {
      bcdhigh++;
      Value -= 10;
    }
  return  (uint8_t)((uint8_t)(bcdhigh << 4) | Value);
};

//after find device try to set high speed uart
void SerialSi3kManager::setHighBaudRate(){
  if(serial->isOpen()){
      unsigned int b = 230400;
      uint8_t byte_1 =  b/10000;
      uint8_t byte_2 = (b%10000)/100;
      sendCommand(createCommand(0x3C,byte_1,byte_2));
      serial->setBaudRate(b);
      qDebug()<<"speed is setted: "<<serial->baudRate();
      Logger::logInfo("speed is setted: " + QString::number(serial->baudRate()).toStdString());
    }
};


//send to device cmd for set baudrate 9600
void SerialSi3kManager::resetSpeed(){
  if(serial->isOpen()){
      if(storage->getModelDevice() == DEV_SI3K){
      QByteArray response = sendCommandAndWait(createCommand(0x3C,0x00,0x60));
        }
      QByteArray response = sendCommandAndWait(createCommand(0x3C,0x00,0x60));
      serial->setBaudRate(9600);
    }
};

//this cmd init new values saved in eeprom
void SerialSi3kManager::saveSettings(){
  if(serial->isOpen()){
      QByteArray response = sendCommandAndWait(createCommand(0x40,0x00,0x00));
      serial->waitForBytesWritten();
    }
};


uint16_t SerialSi3kManager::exportBits(QByteArray &data,uint8_t &startBit,uint8_t bitLength,uint32_t iter ){
  uint16_t value = 0;
  for(int i = 0;i<bitLength;++i){
      uint32_t byteIndex = (startBit + i)/8 + iter;
      uint8_t bitIndex = 7-((startBit + i)%8);
      value <<= 1;
      value|= data[byteIndex]>>bitIndex & 0x01;
    }
  startBit += bitLength;
  return value;
};
