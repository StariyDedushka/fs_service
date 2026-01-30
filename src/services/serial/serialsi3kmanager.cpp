#include "serialsi3kmanager.h"

void SerialSi3kManager::waitForAnswer() {
    QEventLoop loop;
    connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
    QTimer::singleShot(500, &loop, &QEventLoop::quit);
    loop.exec();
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

QString SerialSi3kManager::readTimezone() {

    QByteArray timezoneBytes;
    for(int i = 0; i <= 5; i++) {
        writeData(createCommand(7, 0, EEPROM_TIMEZONE_SHIFT + i));
        waitForAnswer();
        timezoneBytes.append(receivedData[i]);
        Logger::logInfo(QString("Received timezone byte №%1: %2").arg(i).arg(timezoneBytes[i]).toStdString());
    }

    return timezoneBytes;
}

int SerialSi3kManager::readInspections() {
    writeData(createCommand(58, 0, 0));
    waitForAnswer();
    if(receivedData.size() == 0) {
        Logger::logError("No inspections data received");
        emit error_nullInspectionsData();
        return -1;
    }
    int inspectionsSize = static_cast<int>(receivedData[0]);
    if(inspectionsSize == 0) {
        Logger::logError("Received null inspections data");
        emit error_nullInspectionsData();
        return -1;
    }
    QByteArray inspectionsBuffer;
    writeData(createCommand(59, 0, 0));
    waitForAnswer();

    if(receivedData.size() == 0)
        return -1;

    for(int i = 0; i < inspectionsSize; i++) {
        for(int j = 0; j <= 4; j++)
            inspectionsBuffer[i * 5 + j] = receivedData[i];

        // swapping bytes
        std::swap(inspectionsBuffer[i * 5 + 1], inspectionsBuffer[i * 5 + 2]);
        std::swap(inspectionsBuffer[i * 5 + 3], inspectionsBuffer[i * 5 + 4]);
    }

    Logger::logInfo(QString("Returned SI-3K's inspections buffer size: %1").arg(inspectionsSize).toStdString());
    return inspectionsSize;
}

void SerialSi3kManager::readLogs() {
    QByteArray logBuffer;
    std::byte b;
    int l = askLogSize();
    if(l > 0) {
        writeData(createCommand(56, 0, 0));
        waitForAnswer();
        for(int i = 0; i < l; i++) {
            if(receivedData.size() == 0) {
                Logger::logWarning("Received log data is empty");
                emit warn_nullLogData();
                return;
            }
            logBuffer.append(serial->read(1));
        }
    }
    Logger::logError("Received null log size from connected device");
    emit error_nullLogSize();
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
      // 1xx and 2xx will answer with 3 bytes
      for(uint8_t it = 0; it < receivedData.size(); ++it){
          deviceName += deviceInfo[it];
        }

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



//s.n included in answer from device(question "who are you?")
void SerialSi3kManager::readSnDevice(){
  if(serial->isOpen()){
      QByteArray deviceInfo =  storage.getDeviceInfo();
      if(deviceInfo.size() == 32){
          QString str;
          for(int it = 10; it < 16; ++it){
              str += QString::number(deviceInfo[it]);
            }
          storage.setSnDevice(str);
          qDebug()<<"s.n "<<str;
        }
    }
};


//The list of func for filling begin information from device
void SerialSi3kManager::updateData(){
  receivedData.clear();
  readSnDevice();
  receivedData.clear();
  readFwVersion();
  receivedData.clear();
  getTempHumid();
  receivedData.clear();
  getVerificationDate();
  receivedData.clear();
  getControlRange();
  receivedData.clear();
  getBlockSize();
  receivedData.clear();
  readDateTimeFromDevice();
  receivedData.clear();
  statusUpdate(true);
};

void SerialSi3kManager::readDateTimeFromDevice(){
  if(serial->isOpen()){
      receivedData.clear();
      QDateTime dataTime;

      writeData(createCommand(0x3E,0x00,0x00));
      serial->waitForBytesWritten(500);

      waitForAnswer();

      if(receivedData.size() == 5){
          dataTime.setTime(QTime(receivedData[0],receivedData[1],0));
          dataTime.setDate(QDate(2000 + receivedData[4],receivedData[3],receivedData[2]));
          qDebug()<<"dataTime"<<dataTime.toString("dd.MM.yyyy hh:mm");
          storage.setDateTime(dataTime);
          repeatTimes = 0;
        }
      else{
          if(repeatTimes < 10){
              delay(500);
              qDebug()<<"Read divice datetime fail, repeat";
              Logger::logWarning("Failed reading date-time from the device, try again");
              ++repeatTimes;
              readDateTimeFromDevice();
            } else {
              Logger::logError("Failed to read date-time from the device after 10 attempts");
            }
        }


    }
};

void SerialSi3kManager::writeDateTimeFromDevice(){
  if(serial->isOpen()){
      receivedData.clear();
      serial->waitForReadyRead(500);//timeout

      QDateTime dataTime = storage.getDateTime();
      QString hour = QString::number(dataTime.time().hour());
      QString minuts = QString::number(dataTime.time().minute());

      writeData(createCommand(0x27,hour.toUInt(), minuts.toUInt()));
      serial->waitForBytesWritten(500);

      //-----------
      serial->waitForReadyRead(500);//timeout
      QString month = QString::number(dataTime.date().month());
      QString day = QString::number(dataTime.date().day());
      QString year = QString::number(dataTime.date().year());
      QByteArray year_array =  year.toUtf8();
      uint8_t result = (year_array[2]-'0')*10 + (year_array[3]-'0');
      writeData(createCommand(0x28,result, 0x00));
      serial->waitForBytesWritten(500);
      //------------

      serial->waitForReadyRead(500);
      writeData(createCommand(0x29,month.toUInt(), day.toUInt()));
      serial->waitForBytesWritten(100);
    }
};


uint8_t SerialSi3kManager::getPortNumber()const{
  QString PortName = serial->portName();
  QString numberPort = "";
  for(int chr = 3;chr< serial->portName() .size();++chr){
      numberPort += PortName[chr];
    }
  return numberPort.toInt();
};


void SerialSi3kManager::readFlashAddr(const uint8_t cmd, const uint8_t lng, const uint8_t addr, const int byteCount) {
  if (serial->isOpen()) {
      receivedData.clear();
      serial->clear();
      writeData(createCommand(cmd, lng, addr));
      delay(800);

      int retryCount = 0;
      const int maxRetries = 10; // максимальное количество попыток ожидания
      const int waitTimeMs = 1000; // время ожидания в миллисекундах

      while (receivedData.size() < byteCount  &&  retryCount < maxRetries) {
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

      if (retryCount == maxRetries) {
          qWarning() << "Timeout reached: data not fully received.";
        }
    }
}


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
// UNFINISHED: unknown command to set baud rate in device
void SerialSi3kManager::resetSpeed(){
  if(serial->isOpen()){
      writeData(createCommand(0x3C,0x00,0x60));
      delay(500);
      serial->setBaudRate(9600);
    }
};

//this cmd init new values saved in eeprom
void SerialSi3kManager::saveSettings(){
  if(serial->isOpen()){
      writeData(createCommand(0x40,0x00,0x00));
      serial->waitForBytesWritten();
    }
};

//one byte contain value setted control range on device
void SerialSi3kManager::getControlRange(){
  if(storage.getModelDevice() == DEV_SI3K){
      readFlashAddr(0x0A,0x04,0x18,8);
      controlSettings();
    }
};

void SerialSi3kManager::setControlRange(){
  writeControlSettings();
  saveSettings();
};

void SerialSi3kManager::getBlock(){
  if(serial->isOpen() && storage.getBlockSizeValue() != 0){
      int32_t bytes = storage.getBlockSizeValue();
      delay(1000);
      if(bytes>1000){
          setHighBaudRate();
        }
      delay(1000);
      readFlashAddr(0x38,0x00,0x00,bytes);

      storage.setDataBlock(receivedData);
      QString devName = storage.getModelDevice();
      uint8_t from = 21;
      uint16_t DaysAfter2015 = exportBits(receivedData,from,16,0);
      uint16_t Minutes = exportBits(receivedData,from,11,0);
      QDate start(2015,1,1);
      QDate dateFrom =  start.addDays(DaysAfter2015);
      QTime time(0,0,0);
      QTime timeFrom =  time.addSecs(Minutes*60);
      QDateTime fromDateTime;
      fromDateTime.setDate(dateFrom);
      fromDateTime.setTime(timeFrom);
      storage.setFromDateDB(fromDateTime);
      for(int it = receivedData.size()-6;it>0;it-= 6){
          QByteArray temp;
          temp.push_back(receivedData[it]);
          uint8_t flags = receivedData[it]>>4;
          bool flag1 = flags & 0x01;
          bool flag2 = flags & 0x02;
          bool flag3 = flags & 0x04;
          bool flag4 = flags & 0x08;
          if(flag2 && !flag1 && !flag3 && !flag4 && devName == DEV_1XX){
              uint8_t startBit = 5;
              uint16_t ranges = exportBits(receivedData,startBit,16,it);
              uint16_t DaysAfter2015 = exportBits(receivedData,startBit,16,it);
              uint16_t Minutes = exportBits(receivedData,startBit,11,it);

              QDateTime ToDb;
              ToDb.setDate(start.addDays(DaysAfter2015));
              ToDb.setTime(time.addSecs(Minutes*60));
              storage.setToDateDB(ToDb);
              qDebug()<<"we find end date!block number "<<it;
              break;
            }else if(static_cast<unsigned char>(receivedData[it]) == 0x20||static_cast<unsigned char>(receivedData[it]) == 0x30){
              uint8_t startBit = 5;
              uint16_t ranges = exportBits(receivedData,startBit,16,it);
              uint16_t DaysAfter2015 = exportBits(receivedData,startBit,16,it);
              uint16_t Minutes = exportBits(receivedData,startBit,11,it);
              QByteArray temp;
              temp.push_back(receivedData[it]);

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

      QEventLoop loop;
      connect(this, &SerialSi3kManager::dataReady, &loop, &QEventLoop::quit);
      QTimer::singleShot(1000, &loop, &QEventLoop::quit);
      loop.exec();

      uint8_t byte1 = receivedData[0];
      uint8_t byte2 = receivedData[1];
      uint8_t byte3 = receivedData[2];
      uint8_t byte4 = receivedData[3];
      uint32_t result = (byte1<<0)|(byte2<<8)|(byte3<<16)|(byte4<<24);

      storage.setBlockSizeValue(result);
    }
};

void SerialSi3kManager::controlSettings211(){
  int8_t inTempLower = receivedData[0];
  int8_t inTempUpper = receivedData[1];
  uint8_t inHumidLower = receivedData[4];
  uint8_t inHumidUpper = receivedData[5];
  int8_t outTempLower = receivedData[2];
  int8_t outTempUpper = receivedData[3];
  uint8_t outHumidLower = receivedData[6];
  uint8_t outHumidUpper = receivedData[7];
  storage.setRangeFor211(inTempLower,inTempUpper,inHumidLower,inHumidUpper,outTempLower,outTempUpper,outHumidLower,outHumidUpper);
};
