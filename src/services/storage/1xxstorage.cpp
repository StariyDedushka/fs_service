#include "1xxstorage.h"


QString InfoStorage1xx::getModelDevice(){
  return ModelDevice;
};

QByteArray InfoStorage1xx::getDeviceInfo(){
  return deviceInfo;
};


QDateTime InfoStorage1xx::getDateTime(){
  return dateTime;
};

uint InfoStorage1xx::getTimezone() const {
    return utcTimezoneShift;
}

QString InfoStorage1xx::getFwVersion(){
  return fwVersion;
};

QString InfoStorage1xx::getSn(){
  return snDevice;
};

float InfoStorage1xx::getTemperature(){
  return temperature;
};

float InfoStorage1xx::getHumid(){
  return humids;
};

uint8_t InfoStorage1xx::getVolumeLevel(){
  return VolumeLevel;
};

QDate InfoStorage1xx::getVerificationDate(){
  return VerificationDate;
};

uint32_t InfoStorage1xx::getBlockSizeValue(){
  return BlockSizeValue;
};

uint8_t InfoStorage1xx::getRangeValue(){
  return RangeValue;
};

QByteArray InfoStorage1xx::getDataBlock(){
  return DataBlock;
};

bool* InfoStorage1xx::getControlSettings(){
  return controlSettings;
};

int InfoStorage1xx::getControlRangeLower() {
    return currentRange.first;
}

int InfoStorage1xx::getControlRangeUpper() {
    return currentRange.second;
}

  std::tuple<int8_t, int8_t, uint8_t, uint8_t,int8_t, int8_t, uint8_t, uint8_t> InfoStorage1xx::getRangeFor211(){
  return std::make_tuple(InTempLowerControl,InTempUpperControl,InHumidLowerControl,InHumidUpperControl,
                         OutTempLowerControl,OutTempUpperControl,OutHumidLowerControl,OutHumidUpperControl);
};

  bool  InfoStorage1xx::isInnerSensor(){
    return isInSensor;
  };

// == == = == = == = == = setters == == = == = == = == =
void InfoStorage1xx::setModelDevice(const QString& deviceModel){
  ModelDevice = deviceModel;
};

void InfoStorage1xx::setDeviceInfo(const QByteArray& Info){
  deviceInfo = Info;
};

void InfoStorage1xx::setTimezone(int shift) {
    utcTimezoneShift = shift;
    emit timezoneChanged();
}

void InfoStorage1xx::setDateTime(const QString& dt){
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

void InfoStorage1xx::setDateTime(const QDateTime& dt){
  dateTime = dt;
};

void InfoStorage1xx::setDate(const QString& date){
    QDate resultDate;

    QStringList dateList = date.split("/");
    if(dateList.size() > 2) {
        resultDate.setDate(dateList[2].toUInt(), dateList[1].toUInt(), dateList[0].toUInt());

        dateTime.setDate(resultDate);
        Logger::logInfo(QString("Set date in storage to %1").arg(resultDate.toString()).toStdString());
        emit dateChanged();
    }

};

void InfoStorage1xx::setTime(const QString& time){
    QTime resultTime;

    QStringList timeList = time.split(":");
    if(timeList.size() > 1) {
        resultTime.setHMS(timeList[0].toUInt(), timeList[1].toUInt(), 0);

        dateTime.setTime(resultTime);
        Logger::logInfo(QString("Set time in storage to %1").arg(resultTime.toString()).toStdString());
        emit timeChanged();
    }

};

void InfoStorage1xx::setDateTimeNow() {
    dateTime.setDate(QDate::currentDate());
    dateTime.setTime(QTime::currentTime());
    emit dateTimeChanged();
}

void InfoStorage1xx::setFwVersion(const QString& fw){
  fwVersion = fw;
};

void InfoStorage1xx::setSn(const QString& sn){
  snDevice = sn;
};

void InfoStorage1xx::setTemperature(float t){
  temperature = t;
};

void InfoStorage1xx::setHumid(float h){
  humids = h;
};

void InfoStorage1xx::setVolumeLevel(uint8_t level){
  VolumeLevel = level;
};

void InfoStorage1xx::setVerificationDate(const QDate& d){
  VerificationDate = d;
};

void InfoStorage1xx::setBlockSizeValue(uint32_t size){
  BlockSizeValue = size;
};

void InfoStorage1xx::setRangeValue(uint8_t range){
  RangeValue = range;
};

void InfoStorage1xx::setControlRange(const std::pair<int, int>& range) {
    currentRange = range;
    emit controlRangesChanged();
}

void InfoStorage1xx::setDataBlock(const QByteArray& db){
  DataBlock = db;
}


void InfoStorage1xx::setControlRangeLower(int limit) {
    currentRange.first = limit;
    emit controlRangesChanged();
}

void InfoStorage1xx::setControlRangeUpper(int limit) {
    currentRange.second = limit;
    emit controlRangesChanged();
}

void InfoStorage1xx::setControlSettings(bool* array){
    for(uint8_t it = 1;it <= 9;++it)
        controlSettings[it] = array[it];
};

void InfoStorage1xx::setRangeFor211(int8_t InTempLower, int8_t InTempUpper, uint8_t InHumidLower, uint8_t InHumidUpper,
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

void InfoStorage1xx::setSensorType211(bool isInner){
  isInSensor = isInner;
}
