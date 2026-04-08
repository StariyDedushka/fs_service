#include "1xxstorage.h"


  std::tuple<int8_t, int8_t, uint8_t, uint8_t,int8_t, int8_t, uint8_t, uint8_t> InfoStorage1xx::getRangeFor211(){
  return std::make_tuple(InTempLowerControl,InTempUpperControl,InHumidLowerControl,InHumidUpperControl,
                         OutTempLowerControl,OutTempUpperControl,OutHumidLowerControl,OutHumidUpperControl);
};

// == == = == = == = == = setters == == = == = == = == =
void InfoStorage1xx::setModelDevice(const QString& deviceModel){
  ModelDevice = deviceModel;
};

void InfoStorage1xx::setDeviceInfo(const QByteArray& Info){
  deviceInfo = Info;
};

void InfoStorage1xx::setLocation(const QString& place) {
    location = place;
    Logger::logInfo("Set location of device in SI3K storage: " + location.toStdString());
}

void InfoStorage1xx::setResponsible(const QString& name) {
    responsible = name;
    Logger::logInfo("Set responsible person's name in SI3K storage: " + name.toStdString());
}

void InfoStorage1xx::setCompany(const QString& company) {
    companyName = company;
    Logger::logInfo("Set company name in SI3K storage: " + company.toStdString());
}

void InfoStorage1xx::setTimezone(int shift) {
    utcTimezoneShift = shift;
    emit timezoneChanged();
}

<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
void InfoStorage1xx::setMeasureInterval(int interval) {
    measureTimeInterval = interval;
}

void InfoStorage1xx::setStartDelay(int delay) {
    startDelay = delay;
=======
=======
>>>>>>> dev1
=======
>>>>>>> dev1
void InfoStorage1xx::setMeasureInterval(int minutes) {
    measureTimeInterval = minutes;
}

void InfoStorage1xx::setStartDelay(int minutes) {
    measureStartDelay = minutes;
<<<<<<< HEAD
<<<<<<< HEAD
>>>>>>> dev1
=======
>>>>>>> dev1
=======
>>>>>>> dev1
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
    emit snChanged();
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

void InfoStorage1xx::setDataBlock(const QByteArray& db){
  DataBlock = db;
}


void InfoStorage1xx::setControlRangeLower(const QString& field, int limit) {
    currentRanges[field].first = limit;
    emit controlRangesChanged(field, limit, getControlRangeUpper(field));
}

void InfoStorage1xx::setControlRangeUpper(const QString& field, int limit) {
    currentRanges[field].second = limit;
    emit controlRangesChanged(field, getControlRangeLower(field), limit);
}

void InfoStorage1xx::setControlRange(const QString& field, int min, int max) {
    currentRanges[field].first = min;
    currentRanges[field].second = max;
    emit controlRangesChanged(field, min, max);
}

void InfoStorage1xx::setControlSettings(bool* array){
    for(uint8_t it = 1;it < 9;++it)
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


void InfoStorage1xx::setLogData(const QVector<Data::LogPoint>& data) {
    Logger::logInfo("Setting new log data");
    logs = data;
    filterLogRecords(logs);
    decimateLogToSize(logs);
    emit logsDataChanged(logs);
}

void InfoStorage1xx::filterLogRecords(QVector<Data::LogPoint>& data) {
<<<<<<< HEAD
<<<<<<< HEAD
=======

>>>>>>> dev1
=======

>>>>>>> dev1
    if (data.size() < 5) return;

    const float threshold = 10.0f;

    for (int i = data.size() - 3; i >= 2; --i) {
        float vals[5] = {
            data[i-2].tempC, data[i-1].tempC, data[i].tempC,
            data[i+1].tempC, data[i+2].tempC
        };
        std::sort(std::begin(vals), std::end(vals));

        if (qAbs(data[i].tempC - vals[2]) > threshold)
            data.removeAt(i);
    }

    Logger::logInfo("After filtering: " + std::to_string(data.size()) + " records remain");
}

void InfoStorage1xx::decimateLogToSize(QVector<Data::LogPoint>& data) {
<<<<<<< HEAD
<<<<<<< HEAD
    const float targetSize = 300.0;
=======
    const float targetSize = 200.0;
>>>>>>> dev1
=======
    const float targetSize = 200.0;
>>>>>>> dev1
    int decimationRate = qRound(data.size() / targetSize);
    if (decimationRate == 0)
        return;
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
    Logger::logInfo("After decimation: " + std::to_string(data.size()) + " records");
<<<<<<< HEAD
<<<<<<< HEAD
}
=======
=======
>>>>>>> dev1
}

void InfoStorage1xx::cutLogData(QVector<Data::LogPoint>& data) {
    for(int i = data.size(); i > 0; i--) {
        if(data.at(i).timestamp < logStartTime + logStartTime * logDataStart
           || data.at(i).timestamp > logEndTime * logDataEnd)
            data.removeAt(i);
    }
}

void InfoStorage1xx::setLogTimePeriod(long start, long end) {
    logStartTime = start;
    logEndTime = end;
    emit logsTimePeriodChanged();
}

<<<<<<< HEAD
void InfoStorage1xx::setLogDataStart(double val) {
    logDataStart = val;
}

void InfoStorage1xx::setLogDataEnd(double val) {
    logDataEnd = val;
}
>>>>>>> dev1
=======

void InfoStorage1xx::setLogDataRange(double from, double to) {
    logDataStart = from;
    logDataEnd = to;
    logsFiltered = logs;
    filterLogRecords(logsFiltered);
    cutLogData(logsFiltered);
    decimateLogToSize(logsFiltered);
    emit logsDataChanged(logsFiltered);
}
>>>>>>> dev1
