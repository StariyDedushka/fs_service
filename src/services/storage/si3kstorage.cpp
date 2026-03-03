#include "si3kstorage.h"


QString Si3kInfoStorage::getModelDevice(){
  return ModelDevice;
};

QByteArray Si3kInfoStorage::getDeviceInfo(){
  return deviceInfo;
};


QDateTime Si3kInfoStorage::getDateTime(){
  return dateTime;
};

uint Si3kInfoStorage::getTimezone() const {
    return utcTimezoneShift;
}

QString Si3kInfoStorage::getFwVersion(){
  return fwVersion;
};

QString Si3kInfoStorage::getSn(){
  return snDevice;
};


QDate Si3kInfoStorage::getVerificationDate(){
  return VerificationDate;
};


int Si3kInfoStorage::getControlRangeLower() {
    return currentRange.first;
}

int Si3kInfoStorage::getControlRangeUpper() {
    return currentRange.second;
}


void Si3kInfoStorage::setModelDevice(const QString& deviceModel){
  ModelDevice = deviceModel;
};


void Si3kInfoStorage::setTimezone(int shift) {
    utcTimezoneShift = shift;
    emit timezoneChanged();
}

void Si3kInfoStorage::setDateTime(const QDateTime& dt){
  dateTime = dt;
};

void Si3kInfoStorage::setDateTime(const QString& dt){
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

void Si3kInfoStorage::setDate(const QString& date){
    QDate resultDate;

    QStringList dateList = date.split("/");
    if(dateList.size() > 2) {
        resultDate.setDate(dateList[2].toUInt(), dateList[1].toUInt(), dateList[0].toUInt());

        dateTime.setDate(resultDate);
        Logger::logInfo(QString("Set date in storage to %1").arg(resultDate.toString()).toStdString());
        emit dateChanged();
    }

};

void Si3kInfoStorage::setTime(const QString& time){
    QTime resultTime;

    QStringList timeList = time.split(":");
    if(timeList.size() > 1) {
        resultTime.setHMS(timeList[0].toUInt(), timeList[1].toUInt(), 0);

        dateTime.setTime(resultTime);
        Logger::logInfo(QString("Set time in storage to %1").arg(resultTime.toString()).toStdString());
        emit timeChanged();
    }

};

void Si3kInfoStorage::setDateTimeNow() {
    dateTime.setDate(QDate::currentDate());
    dateTime.setTime(QTime::currentTime());
    emit dateTimeChanged();
}

void Si3kInfoStorage::setFwVersion(const QString& fw){
  fwVersion = fw;
};

void Si3kInfoStorage::setSn(const QString& sn){
  snDevice = sn;
};

void Si3kInfoStorage::setTemperature(float t){
  temperature = t;
};


void Si3kInfoStorage::setVerificationDate(const QDate& d){
  VerificationDate = d;
};


void Si3kInfoStorage::setControlRange(const std::pair<int, int>& range) {
    currentRange = range;
    emit controlRangesChanged();
}

void Si3kInfoStorage::setControlRangeLower(int limit) {
    currentRange.first = limit;
    emit controlRangesChanged();
}

void Si3kInfoStorage::setControlRangeUpper(int limit) {
    currentRange.second = limit;
    emit controlRangesChanged();
}
