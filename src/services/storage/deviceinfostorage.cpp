#include "deviceinfostorage.h"

DeviceInfoStorage* DeviceInfoStorage::instancePtr = nullptr;

DeviceInfoStorage* DeviceInfoStorage::instance(){
    if(instancePtr == nullptr)
        instancePtr = new DeviceInfoStorage();
  return instancePtr;
} ;

// == == = == = == = == = getters == == = == = == = == = 
QString DeviceInfoStorage::getModelDevice(){
  return ModelDevice;
};

QByteArray DeviceInfoStorage::getDeviceInfo(){
  return deviceInfo;
};


QDateTime DeviceInfoStorage::getDateTime(){
  return dateTime;
};

uint DeviceInfoStorage::getTimezone() const {
    return utcTimezoneShift;
}

QString DeviceInfoStorage::getFwVersion(){
  return fwVersion;
};

QString DeviceInfoStorage::getSnDevice(){
  return snDevice;
};

float DeviceInfoStorage::getTemperature(){
  return temperature;
};

float DeviceInfoStorage::getHumid(){
  return humids;
};

uint8_t DeviceInfoStorage::getVolumeLevel(){
  return VolumeLevel;
};

QDate DeviceInfoStorage::getVerificationDate(){
  return VerificationDate;
};

uint32_t DeviceInfoStorage::getBlockSizeValue(){
  return BlockSizeValue;
};

uint8_t DeviceInfoStorage::getRangeValue(){
  return RangeValue;
};

QByteArray DeviceInfoStorage::getDataBlock(){
  return DataBlock;
};

QDateTime DeviceInfoStorage::getFromDateDB(){
  return FromDB;
};

QDateTime DeviceInfoStorage::getToDateDB(){
  return ToDB;
};

bool* DeviceInfoStorage::getControlSettings(){
  return controlSettings;
};

int DeviceInfoStorage::getControlRangeLower() {
    return currentRange.first;
}

int DeviceInfoStorage::getControlRangeUpper() {
    return currentRange.second;
}

QString  DeviceInfoStorage::getDataBasePath(){
  return DBasePath;
};

QString  DeviceInfoStorage::getCsvPath(){
  return CsvPath;
};

QString  DeviceInfoStorage::getPdfPath(){
  return PdfPath;
};

  std::tuple<int8_t, int8_t, uint8_t, uint8_t,int8_t, int8_t, uint8_t, uint8_t> DeviceInfoStorage::getRangeFor211(){
  return std::make_tuple(InTempLowerControl,InTempUpperControl,InHumidLowerControl,InHumidUpperControl,
                         OutTempLowerControl,OutTempUpperControl,OutHumidLowerControl,OutHumidUpperControl);
};

  bool  DeviceInfoStorage::isInnerSensor(){
    return isInSensor;
  };

// == == = == = == = == = setters == == = == = == = == = 
void DeviceInfoStorage::setModelDevice(QString deviceModel){
  ModelDevice = deviceModel;
};

void DeviceInfoStorage::setDeviceInfo(QByteArray Info){
  deviceInfo = Info;
};

void DeviceInfoStorage::setTimezone(int shift) {
    utcTimezoneShift = shift;
    emit timezoneChanged();
}

void DeviceInfoStorage::setDateTime(QDateTime dt){
  dateTime = dt;
};

void DeviceInfoStorage::setDateTime(const QString& dt){
    QDate resultDate;
    QTime resultTime;
    QStringList dateTimeList = dt.split(" ");

    QStringList date = dateTimeList[0].split("/");
    resultDate.setDate(date[0].toUInt(), date[1].toUInt(), date[2].toUInt());

    QStringList time = dateTimeList[1].split(":");
    resultDate.setDate(time[0].toUInt(), time[1].toUInt(), time[2].toUInt());

    dateTime.setDate(resultDate);
    dateTime.setTime(resultTime);
    emit dateTimeChanged();
};

void DeviceInfoStorage::setDate(const QString& date){
    QDate resultDate;

    QStringList dateList = date.split("/");
    if(dateList.size() > 2) {
        resultDate.setDate(dateList[2].toUInt(), dateList[1].toUInt(), dateList[0].toUInt());

        dateTime.setDate(resultDate);
        Logger::logInfo(QString("Set date in storage to %1").arg(resultDate.toString()).toStdString());
        emit dateChanged();
    }

};

void DeviceInfoStorage::setTime(const QString& time){
    QTime resultTime;

    QStringList timeList = time.split(":");
    if(timeList.size() > 1) {
        resultTime.setHMS(timeList[0].toUInt(), timeList[1].toUInt(), 0);

        dateTime.setTime(resultTime);
        Logger::logInfo(QString("Set time in storage to %1").arg(resultTime.toString()).toStdString());
        emit timeChanged();
    }

};

void DeviceInfoStorage::setDateTimeNow() {
    dateTime.setDate(QDate::currentDate());
    dateTime.setTime(QTime::currentTime());
    emit dateTimeChanged();
}

void DeviceInfoStorage::setFwVersion(QString fw){
  fwVersion = fw;
};

void DeviceInfoStorage::setSnDevice(QString sn){
  snDevice = sn;
};

void DeviceInfoStorage::setTemperature(float t){
  temperature = t;
};

void DeviceInfoStorage::setHumid(float h){
  humids = h;
};

void DeviceInfoStorage::setVolumeLevel(uint8_t level){
  VolumeLevel = level;
};

void DeviceInfoStorage::setVerificationDate(QDate d){
  VerificationDate = d;
};

void DeviceInfoStorage::setBlockSizeValue(uint32_t size){
  BlockSizeValue = size;
};

void DeviceInfoStorage::setRangeValue(uint8_t range){
  RangeValue = range;
};

void DeviceInfoStorage::setControlRange(std::pair<int, int> range) {
    currentRange = range;
    emit controlRangesChanged();
}

void DeviceInfoStorage::setDataBlock(QByteArray db){
  DataBlock = db;
}

void DeviceInfoStorage::setFromDateDB(QDateTime from){
   FromDB = from;
};

void DeviceInfoStorage::setToDateDB(QDateTime to){
  ToDB = to;
};

void DeviceInfoStorage::setControlSettings(bool* array){
    for(uint8_t it = 1;it <= 9;++it)
        controlSettings[it] = array[it];
};

void  DeviceInfoStorage::setDataBasePath(QString path){
  DBasePath = path;
};

void  DeviceInfoStorage::setCsvPath(QString path){
  CsvPath = path;
};

void  DeviceInfoStorage::setPdfPath(QString path){
  PdfPath = path;
};

void DeviceInfoStorage::setRangeFor211(int8_t InTempLower, int8_t InTempUpper, uint8_t InHumidLower, uint8_t InHumidUpper,
                                       int8_t OutTempLower, int8_t OutTempUpper, uint8_t OutHumidLower, uint8_t OutHumidUpper){
  InTempLowerControl = InTempLower;
  InTempUpperControl = InTempUpper;
  InHumidLowerControl = InHumidLower;
  InHumidUpperControl = InHumidUpper;
  OutTempLowerControl = OutTempLower;
  OutTempUpperControl = OutTempUpper;
  OutHumidLowerControl = OutHumidLower;
  OutHumidUpperControl = OutHumidUpper;
};

void DeviceInfoStorage::setSensorType211(bool isInner){
  isInSensor = isInner;
}

