#include "serialsi3kmanager.h"

#include <QDebug>//for debug


SerialSi3kManager::SerialSi3kManager()
    : serial(new QSerialPort(this))
    , storage(*DeviceInfoStorage::instance())
{
    initComPort();
    connect(serial, &QSerialPort::readyRead, this, &SerialSi3kManager::handleReadyRead);
    connect(serial, &QSerialPort::errorOccurred, this, &SerialSi3kManager::handlePortError);
};


SerialSi3kManager::~SerialSi3kManager()
{
    delete serial;
};

void SerialSi3kManager::waitForAnswer() {
    QEventLoop loop;
    connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
    QTimer::singleShot(500, &loop, &QEventLoop::quit);
    loop.exec();
}

void SerialSi3kManager::handlePortError(QSerialPort::SerialPortError error) {
    Logger::logError(QString::number(static_cast<int>(error)).toStdString());
}

int SerialSi3kManager::askLogSize() {
    receivedData.clear();
    if(serial->isOpen()) {
        writeData(createCommand(55, 0x0, 0x0));
        serial->waitForBytesWritten(300);
        QByteArray logSizeBytes;
        waitForAnswer();
        logSizeBytes = receivedData;

        // inversing byte order to get the correct log size
        for(int i = 0; i <= 1; i++)
            std::swap(logSizeBytes[3 - i], logSizeBytes[i]);

        // assembling a 4-byte number from 4 separate bytes
        int logSize = (logSizeBytes[3] << 24) | (logSizeBytes[2] << 16)
                      | (logSizeBytes[1] << 8) | logSizeBytes[0];
        int progress = logSize / 100;
        if(progress <= 0)
            progress = 1;
        Logger::logInfo(QString("Received SI-3K's log size: %1").arg(logSize).toStdString());
        return logSize;
    }
    Logger::logError("Serial port is not open");
    return -1;
}

int SerialSi3kManager::readTimezone() {

    QByteArray timezoneBytes;
    for(int i = 0; i <= 5; i++) {
        writeData(createCommand(7, 0, storage.getTimezone() + i));
        waitForAnswer();
        timezoneBytes.append(receivedData);
        Logger::logInfo(QString("Received timezone byte №%1: %2").arg(timezoneBytes[i]).arg(receivedData).toStdString());
    }

    return timezoneBytes.toInt();
}

int SerialSi3kManager::readInspections() {
    writeData(createCommand(58, 0, 0));
    waitForAnswer();
    if(receivedData.size() == 0) {
        Logger::logError("No inspections data received");
        return -1;
    }
    int inspectionsSize = static_cast<int>(receivedData[0]);
    if(inspectionsSize == 0) {
        Logger::logError("Received empty inspections data");
        return -1;
    }
    QByteArray inspectionsBuffer;
    writeData(createCommand(59, 0, 0));
    waitForAnswer();
    for(int i = 0; i < inspectionsSize; i++) {
        for(int j = 0; j <= 4; j++) {
            if(receivedData.size() != 0) {
                inspectionsBuffer[i * 5 + j] = receivedData[i];
            }
        }
        // swapping bytes
        std::swap(inspectionsBuffer[i * 5 + 1], inspectionsBuffer[i * 5 + 2]);
        std::swap(inspectionsBuffer[i * 5 + 3], inspectionsBuffer[i * 5 + 4]);
    }

    Logger::logInfo(QString("Returned SI-3K's inspections size: %1").arg(inspectionsSize).toStdString());
    return inspectionsSize;
}

void SerialSi3kManager::readLogs() {
    QByteArray logBuffer;
    int l = askLogSize();
    if(l > 0) {
        writeData(createCommand(56, 0, 0));
        waitForAnswer();
        if(receivedData.size() == 0) {
            Logger::logWarning("Received log data is empty");
            return;
        }
        for(int i = 0; i < l; i++)
            logBuffer.append(receivedData[i]);
    } else
        Logger::logError("Received null log size from connected device");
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
      receivedData.clear();

    // asking si3k
    writeData(createCommand(57, 0x00, 0x00));
    serial->waitForBytesWritten(300);

    waitForAnswer();

    QString deviceName;
    storage.setDeviceInfo(receivedData);
    QByteArray deviceInfo = storage.getDeviceInfo();

    // SI3K will answer with 2 bytes during the handshake,
    for(uint8_t it = 0; it < receivedData.size(); ++it){
        deviceName += deviceInfo[it];
      }
    Logger::logInfo("Received handshake data: " + QString::number(receivedData.size()).toStdString()
                      + " bytes: " + deviceName.toStdString());

    storage.setModelDevice(deviceName);

    if(deviceName != DEV_SI3K){

        qDebug() << serial->portName() << "received no valid answer";
        Logger::logWarning(serial->portName().toStdString() + " received no valid answer");
        closeSerialPort();

        return false;

      } else {
        qDebug() << "hello " << deviceName << "\n";
        Logger::logInfo(serial->portName().toStdString() + " connected device " + deviceName.toStdString());
        QString PortName = serial->portName();
        QString numberPort = "";

        for(int chr = 3; chr < PortName.size(); ++chr){
            numberPort += PortName[chr];
          }

        return true;
      }
    }
  else {
      Logger::logError("Serial port is not open");
      return false;
    }
};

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
              // break;
            }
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
void SerialSi3kManager::writeData(const QByteArray &data){
  const qint64 written = serial->write(data);//maybe we can use less capacity value
  if (written  ==  data.size()) {
      qDebug()<<written<<" bytes were written";
      Logger::logInfo(QString::number(written).toStdString() + " bytes written to port");
    } else {
      qDebug()<<"Failed to write all data to port %1.\n"
                "Error: " << serial->errorString()<< "\n";
      Logger::logError("Failed to write all data to" + serial->portName().toStdString() + "Error: " + serial->errorString().toStdString());
    }
};


//-------------------------------------------------------------
//separate command to get fw
// void SerialSi3kManager::readFwVersion(){
//   if(serial->isOpen()){
//       QString fwVersion;
//       delay(300);
//       writeData(createCommand(0x3D,0x00,0x00)); //command #58, data1 = 0, data2 = 0
//       serial->waitForBytesWritten(500);

//         waitForAnswer();

//       if(receivedData.size() == 5){
//           for(const char& it:std::as_const(receivedData)){
//               fwVersion += QString::number(it);
//             }
//           storage.setFwVersion(fwVersion);
//           repeatTimes = 0;
//         }
//       else{
//           if(repeatTimes < 10){
//               qDebug()<<"Failed to get fw, repeat";
//               Logger::logWarning("Failed getting firmware version, repeat");
//               receivedData.clear();
//               ++repeatTimes;
//               delay(500);
//               readFwVersion();
//             }else{
//               Logger::logWarning("Failed to get firmware version, tried 10 times");
//             }
//         }
//       qDebug()<<"fw: "<<fwVersion;
//     }
// };

//s.n included in answer from device(question "who are you?")
// void SerialSi3kManager::readSnDevice(){
//   if(serial->isOpen()){
//       QByteArray deviceInfo =  storage.getDeviceInfo();
//       if(deviceInfo.size()  ==  32){
//           QString str;
//           for(int it = 10; it < 16; ++it){
//               str += QString::number(deviceInfo[it]);
//             }
//           storage.setSnDevice(str);
//           qDebug()<<"s.n "<<str;
//         }
//     }
// };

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
    return cmd_arr;
};

//The list of func for filling begin information from device
void SerialSi3kManager::updateData(){
    receivedData.clear();
    readLogs();
    readInspections();
    readTimezone();
    statusUpdate(true);
};

// void SerialSi3kManager::readDateTimeFromDevice(){
//   if(serial->isOpen()){
//       receivedData.clear();
//       QDateTime dataTime;

//       writeData(createCommand(0x3E,0x00,0x00));
//       serial->waitForBytesWritten(500);

//       //-------for async read
//       QEventLoop loop;
//       connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
//       QTimer::singleShot(1000, &loop, &QEventLoop::quit);
//       loop.exec();
//       //------------

//       if(receivedData.size() == 5){
//           dataTime.setTime(QTime(receivedData[0],receivedData[1],0));
//           dataTime.setDate(QDate(2000 + receivedData[4],receivedData[3],receivedData[2]));
//           qDebug()<<"dataTime"<<dataTime.toString("dd.MM.yyyy hh:mm");
//           storage.setDateTime(dataTime);
//           repeatTimes = 0;
//         }
//       else{
//           if(repeatTimes<10){
//               delay(500);
//               qDebug()<<"Read divice datetime fail, repeat";
//               Logger::logWarning("Read divice datetime fail, repeat to read");
//               ++repeatTimes;
//               readDateTimeFromDevice();
//             }else{
//               Logger::logError("Read divice datetime fail, tryed more 10 times");
//             }
//         }
//     }
// };

// void SerialSi3kManager::writeDateTimeFromDevice(){
//   if(serial->isOpen()){
//       receivedData.clear();
//       serial->waitForReadyRead(500);//timeout

//       QDateTime dataTime = storage.getDateTime();
//       QString hour = QString::number(dataTime.time().hour());
//       QString minuts = QString::number(dataTime.time().minute());

//       writeData(createCommand(0x27,hour.toUInt(), minuts.toUInt()));
//       serial->waitForBytesWritten(500);

//       //-----------
//       serial->waitForReadyRead(500);//timeout
//       QString month = QString::number(dataTime.date().month());
//       QString day = QString::number(dataTime.date().day());
//       QString year = QString::number(dataTime.date().year());
//       QByteArray year_array =  year.toUtf8();
//       uint8_t result = (year_array[2]-'0')*10 + (year_array[3]-'0');
//       writeData(createCommand(0x28,result, 0x00));
//       serial->waitForBytesWritten(500);
//       //------------

//       serial->waitForReadyRead(500);
//       writeData(createCommand(0x29,month.toUInt(), day.toUInt()));
//       serial->waitForBytesWritten(100);
//     }
// };

void SerialSi3kManager::statusUpdate(const bool &status){
  isConnected = status;
};

void SerialSi3kManager::setPort(const uint8_t &Nport){

  // QString str = "COM" + QString::number(Nport); // windows
    QString str = "ttyUSB0";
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

//----------- slot for update
void SerialSi3kManager::handleReadyRead(){
    receivedData.clear();
    while(serial->bytesAvailable()){
        receivedData.append(serial->readAll());
    }
    emit dataReady();
};

void SerialSi3kManager::delay(int milliseconds) {
  QEventLoop loop;
  QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
  loop.exec();
};

//get current values from device
// void SerialSi3kManager::getTempHumid(){
//   if(serial->isOpen()){
//       receivedData.clear();
//       delay(300);
//       writeData(createCommand(0x14,0x00,0x00));
//       serial->waitForBytesWritten(500);

//       QEventLoop loop;
//       connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
//       QTimer::singleShot(1000, &loop, &QEventLoop::quit);
//       loop.exec();

//       if(receivedData.size() == 8){
//           uint16_t temp = (static_cast<uint16_t>(static_cast<uint8_t>(receivedData[0]) << 8)) | static_cast<uint8_t>(receivedData[1]);
//           uint16_t humid = (static_cast<uint16_t>(static_cast<uint8_t>(receivedData[4]) << 8)) | static_cast<uint8_t>(receivedData[5]);
//           storage.setTemperature(temp*0.1);
//           storage.setHumid(humid*0.1);
//           qDebug()<<"temp: "<<temp*0.1<<"humid"<<humid*0.1;
//           Logger::logInfo("temp: " + QString::number(temp*0.1).toStdString() + ", humid: " + QString::number(humid*0.1).toStdString());
//           repeatTimes = 0;
//         }else{
//           if(repeatTimes<10){
//               delay(500);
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
//      receivedData.clear();
//      serial->clear();
//      writeData(createCommand(cmd,lng,addr));
//      delay(800);
//      while(receivedData.size()<byteCount){
//          QEventLoop loop;
//          connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
//          QTimer::singleShot(1000, &loop, &QEventLoop::quit);
//          loop.exec();
//          processBarValue = receivedData.size();
//        }
//      qDebug()<<"receivedData total:"<<receivedData.size();
//    }
//};
void SerialSi3kManager::readFlashAddr(const uint8_t cmd, const uint8_t lng, const uint8_t addr, const int byteCount) {
  if (serial->isOpen()) {
      receivedData.clear();
      serial->clear();
      writeData(createCommand(cmd, lng, addr));
      delay(800);

      int retryCount = 0;
      const int maxRetries = 10; // максимальное количество попыток ожидания
      const int waitTimeMs = 1000; // время ожидания в миллисекундах

      while (receivedData.size() < byteCount && retryCount < maxRetries) {
          QEventLoop loop;
          connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
          QTimer::singleShot(waitTimeMs, &loop, &QEventLoop::quit);
          loop.exec();

          if (receivedData.size() > static_cast<int>(processBarValue)) {
              retryCount = 0; // если получены новые данные, сбрасываем счетчик попыток
            } else {
              ++retryCount; // увеличиваем счетчик при отсутствии новых данных
            }

          processBarValue = receivedData.size();
        }

      qDebug() << "receivedData total:" << receivedData.size();

      if (retryCount  ==  maxRetries) {
          qWarning() << "Timeout reached: data not fully received.";
        }
    }
}


//create mask user control range
// void SerialSi3kManager::controlSettings(){
//   uint8_t count = 0;
//   uint8_t res = receivedData[1];

//   storage.setRangeValue(receivedData[1]);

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
      writeData(createCommand(0x08,byte,address));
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
//       delay(300);
//     }
//   if(storage.getModelDevice() == DEV_2XX){
//       auto ranges = storage.getRangeFor211();
//       writeToFlashByte(0x44,std::get<0>(ranges));
//       qDebug()<<"iTempL "<<std::get<0>(ranges);
//       delay(400);
//       writeToFlashByte(0x45,std::get<1>(ranges));
//       qDebug()<<"iTempH "<<std::get<1>(ranges);
//       delay(400);
//       writeToFlashByte(0x46,std::get<4>(ranges));
//       qDebug()<<"eTempL "<<std::get<4>(ranges);
//       delay(400);
//       writeToFlashByte(0x47,std::get<5>(ranges));
//       qDebug()<<"eTempH "<<std::get<5>(ranges);
//       delay(400);
//       writeToFlashByte(0x48,std::get<2>(ranges));
//       qDebug()<<"iHumidL "<<std::get<2>(ranges);
//       delay(400);
//       writeToFlashByte(0x49,std::get<3>(ranges));
//       qDebug()<<"iHumidH "<<std::get<3>(ranges);
//       delay(400);
//       writeToFlashByte(0x4A,std::get<6>(ranges));
//       qDebug()<<"eHumidL "<<std::get<6>(ranges);
//       delay(400);
//       writeToFlashByte(0x4B,std::get<7>(ranges));
//       qDebug()<<"eHumidH "<<std::get<7>(ranges);
//       delay(400);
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
//   delay(300);
//   QDate VerificationDate = storage.getVerificationDate();

//   uint8_t date[4];
//   date[0] = static_cast<uint8_t>(VerificationDate.year()/100);
//   date[1] = static_cast<uint8_t>((VerificationDate.year()%100)&0xFF);
//   date[2] = static_cast<uint8_t>((VerificationDate.month()%100)&0xFF);
//   date[3] = static_cast<uint8_t>((VerificationDate.day()%100)&0xFF);

//   for(uint8_t it = 0;it<4;++it){
//       writeToFlashByte((0x12 + it),ByteToBcd(date[it]));
//       delay(500);
//     }
//   //erase cmd 33 on device
//   // writeData(createCommand(0x21,0x00,0x00));
//   //delay(500);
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
      writeData(createCommand(0x3C,byte_1,byte_2));
      delay(800);
      serial->setBaudRate(b);
      qDebug()<<"speed is setted: "<<serial->baudRate();
      Logger::logInfo("speed is setted: " + QString::number(serial->baudRate()).toStdString());
    }
};



//send to device cmd for set baudrate 9600
void SerialSi3kManager::resetSpeed(){
  if(serial->isOpen()){
      if(storage.getModelDevice() == DEV_1XX){
      writeData(createCommand(0x3C,0x00,0x60));
      delay(500);
        }
      writeData(createCommand(0x3C,0x00,0x60));
      delay(500);
      serial->setBaudRate(9600);
    }
};

//this cmd init new values saved in eeprom
// void SerialSi3kManager::saveSettings(){
//   if(serial->isOpen()){
//       writeData(createCommand(0x40,0x00,0x00));
//       serial->waitForBytesWritten();
//     }
// };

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

// void SerialSi3kManager::getBlock(){
//   if(serial->isOpen()&&storage.getBlockSizeValue() != 0){
//       int32_t bytes = storage.getBlockSizeValue();
//       delay(1000);
//       if(bytes>1000){
//           setHighBaudRate();
//         }
//       delay(1000);
//       readFlashAddr(0x38,0x00,0x00,bytes);

//       storage.setDataBlock(receivedData);
//       QString devName = storage.getModelDevice();
//       uint8_t from = 21;
//       uint16_t DaysAfter2015 = exportBits(receivedData,from,16,0);
//       uint16_t Minutes = exportBits(receivedData,from,11,0);
//       QDate start(2015,1,1);
//       QDate dateFrom =  start.addDays(DaysAfter2015);
//       QTime time(0,0,0);
//       QTime timeFrom =  time.addSecs(Minutes*60);
//       QDateTime fromDateTime;
//       fromDateTime.setDate(dateFrom);
//       fromDateTime.setTime(timeFrom);
//       storage.setFromDateDB(fromDateTime);
//       for(int it = receivedData.size()-6;it>0;it-= 6){
//           QByteArray temp;
//           temp.push_back(receivedData[it]);
//           uint8_t flags = receivedData[it]>>4;
//           bool flag1 = flags & 0x01;
//           bool flag2 = flags & 0x02;
//           bool flag3 = flags & 0x04;
//           bool flag4 = flags & 0x08;
//           if(flag2&&!flag1&&!flag3&&!flag4&&devName == DEV_1XX){
//               uint8_t startBit = 5;
//               uint16_t ranges = exportBits(receivedData,startBit,16,it);
//               uint16_t DaysAfter2015 = exportBits(receivedData,startBit,16,it);
//               uint16_t Minutes = exportBits(receivedData,startBit,11,it);

//               QDateTime ToDb;
//               ToDb.setDate(start.addDays(DaysAfter2015));
//               ToDb.setTime(time.addSecs(Minutes*60));
//               storage.setToDateDB(ToDb);
//               qDebug()<<"we find end date!block number "<<it;
//               break;
//             }else if(static_cast<unsigned char>(receivedData[it]) == 0x20||static_cast<unsigned char>(receivedData[it]) == 0x30){
//               uint8_t startBit = 5;
//               uint16_t ranges = exportBits(receivedData,startBit,16,it);
//               uint16_t DaysAfter2015 = exportBits(receivedData,startBit,16,it);
//               uint16_t Minutes = exportBits(receivedData,startBit,11,it);
//               QByteArray temp;
//               temp.push_back(receivedData[it]);

//               qDebug()<<"byte array: "<<temp.toHex().toUpper();

//               QDateTime ToDb;
//               ToDb.setDate(start.addDays(DaysAfter2015));
//               ToDb.setTime(time.addSecs(Minutes*60));
//               storage.setToDateDB(ToDb);
//               qDebug()<<"we find end date for 211!block number "<<it;
//               break;
//             }else{
//               storage.setToDateDB(fromDateTime);
//             }
//         }
//       resetSpeed();
//       emit blockDataReady();
//     }
// };

// void SerialSi3kManager::getAllData(){
//   getBlock();
// };

uint16_t SerialSi3kManager::exportBits(QByteArray &data,uint8_t &startBit,uint8_t bitlengh,uint32_t iter ){
  uint16_t value = 0;
  for(int i = 0;i<bitlengh;++i){
      uint32_t byteIndex = (startBit + i)/8 + iter;
      uint8_t bitIndex = 7-((startBit + i)%8);
      value <<= 1;
      value|= data[byteIndex]>>bitIndex & 0x01;
    }
  startBit += bitlengh;
  return value;
};

void SerialSi3kManager::getBlockSize(){
  receivedData.clear();
  if(serial->isOpen()){

      writeData(createCommand(0x37,0x00,0x00));
      //serial->waitForBytesWritten();
      delay(800);

      waitForAnswer();

      uint8_t byte1 = receivedData[0];
      uint8_t byte2 = receivedData[1];
      uint8_t byte3 = receivedData[2];
      uint8_t byte4 = receivedData[3];
      uint32_t result = (byte1<<0)|(byte2<<8)|(byte3<<16)|(byte4<<24);

      storage.setBlockSizeValue(result);
    }
};

// void SerialSi3kManager::controlSettings211(){
//   int8_t inTempLower = receivedData[0];
//   int8_t inTempUpper = receivedData[1];
//   uint8_t inHumidLower = receivedData[4];
//   uint8_t inHumidUpper = receivedData[5];
//   int8_t outTempLower = receivedData[2];
//   int8_t outTempUpper = receivedData[3];
//   uint8_t outHumidLower = receivedData[6];
//   uint8_t outHumidUpper = receivedData[7];
//   storage.setRangeFor211(inTempLower,inTempUpper,inHumidLower,inHumidUpper,outTempLower,outTempUpper,outHumidLower,outHumidUpper);
// };
