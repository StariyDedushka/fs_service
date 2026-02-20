#include "serialsi3kmanager.h"

#include <QDebug>//for debug
#include <QtEndian>


SerialSi3kManager::SerialSi3kManager()
    : serial(new QSerialPort(this))
    , storage(*DeviceInfoStorage::instance())
{
    initComPort();
    connect(serial, &QSerialPort::errorOccurred,
            this, &SerialSi3kManager::handlePortError);

    interPacketTimer.setSingleShot(true);
    globalTimeoutTimer.setSingleShot(true);

    // starting a read delay timer to lower reading function calls
    connect(serial, &QSerialPort::readyRead, this, [this]() {
        if (!readDelayTimer.isActive()) {
            readDelayTimer.start();
        }
    });

    // read bytes x ms after they have been recieved
    readDelayTimer.setSingleShot(true);
    readDelayTimer.setInterval(60); // 60ms ~= 30 bytes
    connect(&readDelayTimer, &QTimer::timeout, this, &SerialSi3kManager::onDataReceived);

    connect(&interPacketTimer, &QTimer::timeout, this, [this]() {
        QMutexLocker locker(&mutex);
        if (waitingForResponse && activeLoop) {
            Logger::logInfo("Inter-packet timeout, response complete");
            waitingForResponse = false;
            QEventLoop* loop = activeLoop;
            activeLoop = nullptr;
            locker.unlock();
            loop->quit();
        }
    });

    connect(&globalTimeoutTimer, &QTimer::timeout, this, [this]() {
        QMutexLocker locker(&mutex);
        if (waitingForResponse && activeLoop) {
            Logger::logWarning("Global timeout reached");
            waitingForResponse = false;
            QEventLoop* loop = activeLoop;
            activeLoop = nullptr;
            locker.unlock();
            loop->quit();
        }
    });
};


SerialSi3kManager::~SerialSi3kManager()
{
    delete serial;
};

void SerialSi3kManager::handlePortError(QSerialPort::SerialPortError error) {
    Logger::logError(QString::number(static_cast<int>(error)).toStdString());
}

// needs fixing
void SerialSi3kManager::writeTempRanges() {
    std::pair<int, int> range(storage.getControlRangeLower(), storage.getControlRangeUpper());
    QByteArray rangeBytes(range.first, range.second);
    for(int i = 0; i < 12; i++) {
        sendCommand(createCommand(8, rangeBytes[i ^ 1], EEPROM_RANGES_SHIFT + i)); // UNFINISHED

    }

}

// uint SerialSi3kManager::askLogSize() {
//     responseBuffer.clear();
//     if(serial->isOpen()) {
//         QByteArray logSizeBytes = sendCommandAndWait(createCommand(55, 0x0, 0x0));

//         // inversing byte order to get the correct log size
//         // for(int i = 0; i <= 1; i++)
//         //     std::swap(logSizeBytes[3 - i], logSizeBytes[i]);

//         // assembling a 4-byte number from 4 separate bytes
//         uint logSize = (logSizeBytes[3] << 24) | (logSizeBytes[2] << 16)
//                         | (logSizeBytes[1] << 8) | logSizeBytes[0];
//         Logger::logInfo(QString("Received SI-3K's log size: %1").arg(logSize).toStdString());
//         return logSize;
//     }
//     Logger::logError("Serial port is not open");
//     return -1;
// }

void SerialSi3kManager::readTempRanges() {
    QByteArray buf;
    QByteArray result;
    result.resize(6);
    buf.resize(12);
    int lowerLimit = 0;
    int upperLimit = 0;
    for(int i = 0; i < 6; i++) {
        buf.append(sendCommandAndWait(createCommand(7, 0, EEPROM_RANGES_SHIFT + i), 150, 6000));
        for (int i = 0; i <= 5; i++) {
            qint16 j2 = static_cast<qint16>((buf[i + i] << 8) | buf[i + i + 1]);
            if (i == 1) lowerLimit = j2 / 10;
            if (i == 2) upperLimit = j2 / 10;
        }
        storage.setControlRange(std::make_pair(lowerLimit, upperLimit));
        emit tempRangesReadFinished(std::make_pair(lowerLimit, upperLimit));
        Logger::logInfo(QString("Control ranges: min %1; max %2").arg(lowerLimit).arg(upperLimit).toStdString());
    }
}


void SerialSi3kManager::readTimezone() {

    QByteArray timezoneBytes;
    for(int i = 0; i <= 5; i++) {
        timezoneBytes  = sendCommandAndWait(createCommand(7, 0, EEPROM_TIMEZONE_SHIFT + i)); // читаем память в области с часовым поясом
    }
    Logger::logInfo(QString("Set timezone in storage: %1").arg(timezoneBytes.toUInt()).toStdString());
    storage.setTimezone(timezoneBytes.toUInt());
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
        emit inspectionsReadFinished();
    }
}

void SerialSi3kManager::readLogs() {
    emit logsReadStarted();
    QByteArray logBuffer = sendCommandAndWait(createCommand(56, 0, 0), 100, 50000);
    int l = getLogSize().value();
    if(logBuffer.size() == 0) {
        Logger::logWarning("Received log data is empty");
        return;
    }
    if(l != logBuffer.size())
        Logger::logWarning(QString("Received log size value is not equal to actual received log data size\n"
                                   "Size received: %1, size promised: %2")
                                    .arg(logBuffer.size())
                                    .arg(l).toStdString());

    dumpLogs(decodeWithAutoAlign(logBuffer, 0));
    dumpLogsBinary(logBuffer);

    emit logDataReady(decodeWithAutoAlign(logBuffer, 0), readLogStartEndTime());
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
    if (tbits & 0x400) tempDeci = qint16(tbits | 0xF800);
    else tempDeci = qint16(tbits);
    Data::LogPoint p;
    p.tempC = tempDeci / 10.0f;
    p.amount = amount;
    return p;
}

QVector<Data::LogPoint> SerialSi3kManager::decodeLog(const QByteArray& raw) {
    QVector<Data::LogPoint> out;
    const int n = raw.size() / 2;
    out.reserve(n);

    int k = 0;
    // В памяти контроллера хранится количество дубликатов точек в виде числа 0..15.
    // В данном случае дублируем точки в датасете если количество не нулевое
    // Даем время каждой точке с помощью одного счетчика с отсчетом от времени начала записи start
    for (int i = 0; i < n; ++i) {
        quint8 b0 = quint8(raw[2*i]);
        quint8 b1 = quint8(raw[2*i + 1]);
        Data::LogPoint record = decodeRecord(b0, b1);
        for(int j = 0; j < record.amount; j++) {
            k++;
            out.push_back(record);
        }
    }
    Logger::logInfo(QString("Decoded log size: %1").arg(out.size()).toStdString());
    return out;
}


QVector<Data::LogPoint> SerialSi3kManager::decodeLogOffset(const QByteArray& raw, int byteOffset) {
    QVector<Data::LogPoint> out;
    auto start = readLogStartEndTime().first;
    if (byteOffset < 0 || byteOffset > 1) return out;
    const int m = ((raw.size() - byteOffset) / 2);
    out.reserve(m);
    int k = 0;

    for (int i = 0; i < m; ++i) {
        quint8 b0 = quint8(raw[byteOffset + 2*i]);
        quint8 b1 = quint8(raw[byteOffset + 2*i + 1]);
        Data::LogPoint record = decodeRecord(b0, b1);
        for(int j = 0; j < record.amount; j++) {
            k++;
            record.timestamp = start.addSecs(60 * k).toString("dd.MM.yyyy hh:mm");
            out.push_back(record);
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

bool SerialSi3kManager::askSerialPort()
{
  if(serial->isOpen()){

    // asking si3k
    QByteArray response = sendCommandAndWait(createCommand(57, 0x00, 0x00));

    if(response.size() >= 2) {
        QString deviceName;
        quint8 byte1 = static_cast<quint8>(response[0]);
        quint8 byte2 = static_cast<quint8>(response[1]);
        QByteArray deviceInfo;
        deviceInfo.append(static_cast<char>(0));
        storage.setDeviceInfo(deviceInfo);
        deviceName = QString("%1%2").arg(byte1).arg(byte2);

        // Logger::logInfo("Received handshake data: " + QString::number(responseBuffer.size()).toStdString()
        //                 + " bytes: " + responseBuffer.toStdString());

        storage.setModelDevice(deviceName);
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

void SerialSi3kManager::auto_search_com_ports() {

  const QList<QSerialPortInfo> serialPortInfos = QSerialPortInfo::availablePorts();

  for (const QSerialPortInfo &p : serialPortInfos) {
      serial->setPortName(p.portName());
      Logger::logInfo("Found port: " + p.portName().toStdString());
      if (serial->open(QIODevice::ReadWrite)) {
          Logger::logInfo("The port is open. Attempting handshake...");
          if(askSerialPort()){
              updateData();
              return;
            }
          break;
        }
    }
  Logger::logWarning("No devices in the system responded with a valid answer during COM search"
                       " or no valid ports were found");
};

//connect button on manual connection section
void SerialSi3kManager::manualPortConnect(){
  if (serial->open(QIODevice::ReadWrite)) {
      if(askSerialPort()){
          Logger::logInfo("Succesfully connected to port " + getPortName().toStdString());
          updateData();
        }
      else{
          // qDebug()<<"can't open port\n";
          Logger::logWarning("Manually chosen port is not responding");
        }
    }
  Logger::logError("Chosen port is not open");
};

void SerialSi3kManager::closeSerialPort(){
  if (serial->isOpen()){
      // qDebug()<<serial->portName()<<" serial was closed\n";
      Logger::logInfo(serial->portName().toStdString() + " was closed");
      serial->close();
      statusUpdate(false);
    }
};

//prepared query to send to device
// void SerialSi3kManager::QByteArray response = sendCommandAndWait(const QByteArray &data){
//   const qint64 written = serial->write(data);//maybe we can use less capacity value
//   if (written == data.size()) {
//       Logger::logInfo(QString::number(written).toStdString() + " bytes written to port");
//     } else
//       Logger::logError("Failed to write full data to " + serial->portName().toStdString() + "Error: " + serial->errorString().toStdString());
//     serial->waitForBytesWritten(100);
// };



//-------------------------------------------------------------
//separate command to get fw
void SerialSi3kManager::readFwVersion(){
  if(serial->isOpen()){
      QString fwVersion;
      QByteArray response = sendCommandAndWait(createCommand(0x3D,0x00,0x00)); //command #58, data1 = 0, data2 = 0


      if(response.size() == 5){
          for(const char& it:std::as_const(responseBuffer)){
              fwVersion += QString::number(it);
            }
          storage.setFwVersion(fwVersion);
          repeatTimes = 0;
        }
      else{
          if(repeatTimes < 10){
              qDebug()<<"Failed to get fw, repeat";
              Logger::logWarning("Failed getting firmware version, repeat");
              response.clear();
              ++repeatTimes;
              readFwVersion();
            }else{
              Logger::logWarning("Failed to get firmware version, tried 10 times");
            }
        }
      qDebug()<<"fw: "<<fwVersion;
    }
};

//s.n included in answer from device(question "who are you?")
void SerialSi3kManager::readSnDevice(){
  if(serial->isOpen()){
      QByteArray deviceInfo =  storage.getDeviceInfo();
      if(deviceInfo.size()  ==  32){
          QString str;
          for(int it = 10; it < 16; ++it){
              str += QString::number(deviceInfo[it]);
            }
          storage.setSnDevice(str);
          qDebug()<<"s.n "<<str;
        }
    }
};

//----------------------------------------------------------
//build correct request for send to device
QByteArray SerialSi3kManager::createCommand(uint8_t cmd, uint8_t data_1, uint8_t data_2){
    QByteArray cmd_arr;
    cmd_arr.resize(7);
    cmd_arr[0] = 0xF0;
    cmd_arr[1] = 0xEA;
    cmd_arr[2] = 0xE5;
    cmd_arr[3] = cmd;
    cmd_arr[4] = data_1;
    cmd_arr[5] = data_2;
    cmd_arr[6] = cmd + data_1 + data_2;
    Logger::logInfo("Created command: " + QString::number(cmd).toStdString());
    // for(int i = 0; i < cmd_arr.size(); i++) {
    //     Logger::logInfo(QString("cmd_arr[%1]: %2").arg(i).arg(static_cast<uint8_t>(cmd_arr[i])).toStdString());
    // }
    return cmd_arr;
};

//The list of func for filling begin information from device
void SerialSi3kManager::updateData(){
    readLogs();
    readInspections();
    readTimezone();
    readTempRanges();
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
          storage.setDateTime(dataTime);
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
        QDateTime dateTime = storage.getDateTime();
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

bool SerialSi3kManager::getConnectStatus()const{
  return isConnected;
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
    qint64 written = serial->write(command);
    if (written != command.size()) {
        Logger::logError(QString("Write failed: wrote %1 of %2 bytes")
                             .arg(written).arg(command.size()).toStdString());
        return;
    }

    if (!serial->waitForBytesWritten(100)) {
        Logger::logWarning("Bytes written timeout (but data might be sent)");
    }
    QEventLoop loop;
    activeLoop = &loop;
    QTimer::singleShot(50, &loop, &QEventLoop::quit);
    loop.exec();

    Logger::logInfo(QString("Command sent.").toStdString());
}

QByteArray SerialSi3kManager::sendCommandAndWait(const QByteArray& command,
                                                 int interPacketTimeoutMs,
                                                 int globalTimeoutMs) {
    QMutexLocker locker(&mutex);

    if (waitingForResponse) {
        Logger::logError("Already waiting for a response! Command ignored.");
        return QByteArray();
    }

    responseBuffer.clear();
    waitingForResponse = true;

    locker.unlock();

    // Отправка
    qint64 written = serial->write(command);
    if (written != command.size()) {
        Logger::logError(QString("Write failed: wrote %1 of %2 bytes")
                             .arg(written).arg(command.size()).toStdString());
        locker.relock();
        waitingForResponse = false;
        return QByteArray();
    }

    if (!serial->waitForBytesWritten(100)) {
        Logger::logWarning("Bytes written timeout (but data might be sent)");
    }

    Logger::logInfo(QString("Command sent. Waiting (global: %1ms, inter-packet: %2ms)")
                        .arg(globalTimeoutMs).arg(interPacketTimeoutMs).toStdString());

    interPacketTimer.start(interPacketTimeoutMs);
    globalTimeoutTimer.start(globalTimeoutMs);

    // Создаём event loop для ожидания
    QEventLoop loop;
    locker.relock();
    activeLoop = &loop;
    locker.unlock();

    // Ждём данных
    loop.exec();

    // После пробуждения
    locker.relock();
    activeLoop = nullptr;

    interPacketTimer.stop();
    globalTimeoutTimer.stop();

    QByteArray result = responseBuffer;

    if (!result.isEmpty()) {
        Logger::logInfo(QString("Response received: %1 bytes")
                            .arg(result.size()).toStdString());
    } else {
        Logger::logWarning("No response received (timeout or empty)");
    }

    responseBuffer.clear();
    waitingForResponse = false;

    return result;
}

void SerialSi3kManager::cancelWait() {
    QMutexLocker locker(&mutex);
    if (waitingForResponse && activeLoop) {
        Logger::logInfo("Cancelling wait for response");
        waitingForResponse = false;
        QEventLoop* loop = activeLoop;
        activeLoop = nullptr;
        locker.unlock();
        loop->quit();
    }
}

void SerialSi3kManager::onDataReceived() {
    QByteArray newData = serial->readAll();
    if (newData.isEmpty()) return;

    QMutexLocker locker(&mutex);

    if (waitingForResponse) {
        responseBuffer.append(newData);

        // Logger::logInfo(QString("Received %1 bytes, total: %2")
        //                     .arg(newData.size()).arg(responseBuffer.size()).toStdString());

        interPacketTimer.start();
    }
}


//get current values from device
// void SerialSi3kManager::getTempHumid(){
//   if(serial->isOpen()){
//       responseBuffer.clear();
//       wait(300);
//       QByteArray response = sendCommandAndWait(createCommand(0x14,0x00,0x00));
//       serial->waitForBytesWritten(500);

//       QEventLoop loop;
//       connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
//       QTimer::singleShot(1000, &loop, &QEventLoop::quit);
//       loop.exec();

//       if(responseBuffer.size() == 8){
//           uint16_t temp = (static_cast<uint16_t>(static_cast<uint8_t>(responseBuffer[0]) << 8)) | static_cast<uint8_t>(responseBuffer[1]);
//           uint16_t humid = (static_cast<uint16_t>(static_cast<uint8_t>(responseBuffer[4]) << 8)) | static_cast<uint8_t>(responseBuffer[5]);
//           storage.setTemperature(temp*0.1);
//           storage.setHumid(humid*0.1);
//           qDebug()<<"temp: "<<temp*0.1<<"humid"<<humid*0.1;
//           Logger::logInfo("temp: " + QString::number(temp*0.1).toStdString() + ", humid: " + QString::number(humid*0.1).toStdString());
//           repeatTimes = 0;
//         }else{
//           if(repeatTimes<10){
//               wait(500);
//               Logger::logInfo("tempHumid getting fail,repeat to get");
//               qDebug()<<"tempHumid getting fail,repeat";
//               ++repeatTimes;
//               getTempHumid();
//             }else{
//               Logger::logError("tempHumid getting fail,tryed more 10 times");
//             }
//         }
//     }
// };

////only up to 32byte, mean need loop for receive all data
//void SerialSi3kManager::readFlashAddr(const uint8_t cmd,const uint8_t lng, const uint8_t addr,const  int byteCount){
//  if(serial->isOpen()){
//      responseBuffer.clear();
//      serial->clear();
//      QByteArray response = sendCommandAndWait(createCommand(cmd,lng,addr));
//      wait(800);
//      while(responseBuffer.size()<byteCount){
//          QEventLoop loop;
//          connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
//          QTimer::singleShot(1000, &loop, &QEventLoop::quit);
//          loop.exec();
//          processBarValue = responseBuffer.size();
//        }
//      qDebug()<<"responseBuffer total:"<<responseBuffer.size();
//    }
//};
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


//create mask user control range
// void SerialSi3kManager::controlSettings(){
//   uint8_t count = 0;
//   uint8_t res = responseBuffer[1];

//   storage.setRangeValue(responseBuffer[1]);

//   for(int it = 1;it <= 128;it <<= 1){
//       ++count;
//       if(res & it){
//           controllSettings[count] = true;
//         }
//       else{
//           controllSettings[count] = false;
//         }
//     }
//   storage.setControlSettings(controllSettings);
//   qDebug()<<"controllSettings"<<controllSettings;
// };

//write one byte to eeprom device
void SerialSi3kManager::writeToFlashByte(const uint8_t address, const int8_t byte){
  if(serial->isOpen()){
      sendCommand(createCommand(0x08,byte,address));
    }
  if(serial->waitForBytesWritten()){
      qDebug()<<"Byte written";
    }
};

//func for create button push value from true/false mask
//   1    2   4   8
// | # | # | # | # | T C
//   16  48  112 240
// | # | # | # | # |  RH%
//or 0b00000000 where each bit = cell status
// void SerialSi3kManager::createButtonsMaskByte(){
//   uint8_t count_true = 0;

//   for(uint8_t it = 0;it<8;++it){
//       if(controllSettings[it + 1] == true&&it + 1 == 1){
//           count_true += 1;
//         }
//       else{
//           if(controllSettings[it + 1]){
//               count_true += qPow(2,it);
//             }
//         }
//     }
//   storage.setRangeValue(count_true);
// };

//write to device new controll periods
// void SerialSi3kManager::writeControlSettings(){
//   if(storage.getModelDevice() == DEV_1XX){
//       createButtonsMaskByte();
//       writeToFlashByte(0x19,storage.getRangeValue());
//       wait(300);
//     }
//   if(storage.getModelDevice() == DEV_2XX){
//       auto ranges = storage.getRangeFor211();
//       writeToFlashByte(0x44,std::get<0>(ranges));
//       qDebug()<<"iTempL "<<std::get<0>(ranges);
//       wait(400);
//       writeToFlashByte(0x45,std::get<1>(ranges));
//       qDebug()<<"iTempH "<<std::get<1>(ranges);
//       wait(400);
//       writeToFlashByte(0x46,std::get<4>(ranges));
//       qDebug()<<"eTempL "<<std::get<4>(ranges);
//       wait(400);
//       writeToFlashByte(0x47,std::get<5>(ranges));
//       qDebug()<<"eTempH "<<std::get<5>(ranges);
//       wait(400);
//       writeToFlashByte(0x48,std::get<2>(ranges));
//       qDebug()<<"iHumidL "<<std::get<2>(ranges);
//       wait(400);
//       writeToFlashByte(0x49,std::get<3>(ranges));
//       qDebug()<<"iHumidH "<<std::get<3>(ranges);
//       wait(400);
//       writeToFlashByte(0x4A,std::get<6>(ranges));
//       qDebug()<<"eHumidL "<<std::get<6>(ranges);
//       wait(400);
//       writeToFlashByte(0x4B,std::get<7>(ranges));
//       qDebug()<<"eHumidH "<<std::get<7>(ranges);
//       wait(400);
//     }
// };


//receive verification date from device(BCD format) YY YY MM DD
// void SerialSi3kManager::getVerificationDate(){
//   QString year;
//   QString mounth;
//   QString day;

//   QByteArray deviceInfo = storage.getDeviceInfo();

//   year = QString::number(BcdToByte(deviceInfo[28]));
//   year += QString::number(BcdToByte(deviceInfo[29]));
//   mounth = QString::number(BcdToByte(deviceInfo[30]));
//   day = QString::number(BcdToByte(deviceInfo[31]));

//   QDate VerificationDate;
//   VerificationDate.setDate(year.toInt(), mounth.toInt(),day.toInt());
//   if(!VerificationDate.isValid()||VerificationDate.isNull()){
//       qDebug()<<"no valid ver date, getted "<<deviceInfo;
//       Logger::logError("no valid ver date, getted " + deviceInfo.toStdString());
//       // askSerialPort(); without repeat request, healfing in future
//     }
//   storage.setVerificationDate(VerificationDate);
//   qDebug()<<"VerificationDate "<<VerificationDate.toString("dd.MM.yyyy");
//   Logger::logInfo("VerificationDate " + VerificationDate.toString("dd.MM.yyyy").toStdString());
// };

//write new current verification date to device
// void SerialSi3kManager::setVerificationDate(){
//   wait(300);
//   QDate VerificationDate = storage.getVerificationDate();

//   uint8_t date[4];
//   date[0] = static_cast<uint8_t>(VerificationDate.year()/100);
//   date[1] = static_cast<uint8_t>((VerificationDate.year()%100)&0xFF);
//   date[2] = static_cast<uint8_t>((VerificationDate.month()%100)&0xFF);
//   date[3] = static_cast<uint8_t>((VerificationDate.day()%100)&0xFF);

//   for(uint8_t it = 0;it<4;++it){
//       writeToFlashByte((0x12 + it),ByteToBcd(date[it]));
//       wait(500);
//     }
//   //erase cmd 33 on device
//   // QByteArray response = sendCommandAndWait(createCommand(0x21,0x00,0x00));
//   //wait(500);
//   storage.setVerificationDate(VerificationDate);
//   qDebug()<<"new verification date setted";
//   Logger::logWarning("new verification date setted");
//   emit verificationDateRecorded();
// };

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
      if(storage.getModelDevice() == DEV_SI3K){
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

//one byte contain value setted control range on device
// void SerialSi3kManager::getControlRange(){
//   if(storage.getModelDevice() == DEV_1XX){
//       readFlashAddr(0x0A,0x04,0x18,8);
//       controlSettings();
//     }
//   if(storage.getModelDevice() == DEV_2XX){
//       readFlashAddr(0x0A,0x08,0x44,12);
//       controlSettings211();
//     }
// };

// void SerialSi3kManager::setControlRange(){
//   writeControlSettings();
//   saveSettings();
// };

void SerialSi3kManager::getBlock(){
  if(serial->isOpen()&&storage.getBlockSizeValue() != 0){
      int32_t bytes = storage.getBlockSizeValue();
      if(bytes>1000){
          setHighBaudRate();
        }
      readFlashAddr(0x38,0x00,0x00,bytes);

      storage.setDataBlock(responseBuffer);
      QString devName = storage.getModelDevice();
      uint8_t from = 21;
      uint16_t DaysAfter2015 = exportBits(responseBuffer,from,16,0);
      uint16_t Minutes = exportBits(responseBuffer,from,11,0);
      QDate start(2015,1,1);
      QDate dateFrom =  start.addDays(DaysAfter2015);
      QTime time(0,0,0);
      QTime timeFrom =  time.addSecs(Minutes*60);
      QDateTime fromDateTime;
      fromDateTime.setDate(dateFrom);
      fromDateTime.setTime(timeFrom);
      storage.setFromDateDB(fromDateTime);
      for(int it = responseBuffer.size()-6;it>0;it-= 6){
          QByteArray temp;
          temp.push_back(responseBuffer[it]);
          uint8_t flags = responseBuffer[it]>>4;
          bool flag1 = flags & 0x01;
          bool flag2 = flags & 0x02;
          bool flag3 = flags & 0x04;
          bool flag4 = flags & 0x08;
          if(flag2&&!flag1&&!flag3&&!flag4&&devName == DEV_1XX){
              uint8_t startBit = 5;
              // uint16_t ranges = exportBits(responseBuffer,startBit,16,it);
              uint16_t DaysAfter2015 = exportBits(responseBuffer,startBit,16,it);
              uint16_t Minutes = exportBits(responseBuffer,startBit,11,it);

              QDateTime ToDb;
              ToDb.setDate(start.addDays(DaysAfter2015));
              ToDb.setTime(time.addSecs(Minutes*60));
              storage.setToDateDB(ToDb);
              qDebug()<<"we find end date!block number "<<it;
              break;
            }else if(static_cast<unsigned char>(responseBuffer[it]) == 0x20||static_cast<unsigned char>(responseBuffer[it]) == 0x30){
              uint8_t startBit = 5;
              // uint16_t ranges = exportBits(responseBuffer,startBit,16,it);
              uint16_t DaysAfter2015 = exportBits(responseBuffer,startBit,16,it);
              uint16_t Minutes = exportBits(responseBuffer,startBit,11,it);
              QByteArray temp;
              temp.push_back(responseBuffer[it]);

              qDebug()<<"byte array: "<<temp.toHex().toUpper();

              QDateTime ToDb;
              ToDb.setDate(start.addDays(DaysAfter2015));
              ToDb.setTime(time.addSecs(Minutes*60));
              storage.setToDateDB(ToDb);
              qDebug()<<"we find end date for 211!block number "<<it;
              break;
            }else{
              storage.setToDateDB(fromDateTime);
            }
        }
      resetSpeed();
      emit blockDataReady();
    }
};

void SerialSi3kManager::getAllData(){
  getBlock();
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

void SerialSi3kManager::getBlockSize(){
  responseBuffer.clear();
  if(serial->isOpen()){

      QByteArray response = sendCommandAndWait(createCommand(0x37,0x00,0x00));
      //serial->waitForBytesWritten();

      uint8_t byte1 = responseBuffer[0];
      uint8_t byte2 = responseBuffer[1];
      uint8_t byte3 = responseBuffer[2];
      uint8_t byte4 = responseBuffer[3];
      uint32_t result = (byte1<<0)|(byte2<<8)|(byte3<<16)|(byte4<<24);

      storage.setBlockSizeValue(result);
    }
};
