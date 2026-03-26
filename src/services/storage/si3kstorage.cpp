#include "si3kstorage.h"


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

<<<<<<< HEAD
void Si3kInfoStorage::setMeasureInterval(int interval) {
    measureTimeInterval = interval;
}

void Si3kInfoStorage::setStartDelay(int interval) {
    startDelay = interval;
=======
void Si3kInfoStorage::setMeasureInterval(int minutes) {
    measureTimeInterval = minutes;
    Logger::logInfo(QString("Set measure interval in storage: %1").arg(minutes).toStdString());
    emit intervalChanged();
}

void Si3kInfoStorage::setStartDelay(int minutes) {
    measureStartDelay = minutes;
    Logger::logInfo(QString("Set start delay in storage: %1").arg(minutes).toStdString());
    emit startDelayChanged();
>>>>>>> dev1
}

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
    emit fwVersionChanged();
};

void Si3kInfoStorage::setSn(const QString& sn){
    Logger::logInfo(QString("Settings serial number in si3k storage: %1").arg(sn).toStdString());
  snDevice = sn;
    emit snChanged();
};

void Si3kInfoStorage::setTemperature(float t){
  temperature = t;
};


void Si3kInfoStorage::setVerificationDate(const QDate& d){
  VerificationDate = d;
};


void Si3kInfoStorage::setControlRangeLower(const QString& field, int limit) {
    currentRanges[field].first = limit;
    emit controlRangesChanged(field, limit, getControlRangeUpper(field));
}

void Si3kInfoStorage::setControlRangeUpper(const QString& field, int limit) {
    currentRanges[field].second = limit;
    emit controlRangesChanged(field, getControlRangeLower(field), limit);
}

void Si3kInfoStorage::setControlRange(const QString& field, int min, int max) {
    currentRanges[field].first = min;
    currentRanges[field].second = max;
    emit controlRangesChanged(field, min, max);
}

void Si3kInfoStorage::setLogData(const QVector<Data::LogPoint>& data) {
    Logger::logInfo("Setting new log data");
    logs = data;
    filterLogRecords(logs);
    decimateLogToSize(logs);
    emit logsDataChanged(logs);
}

void Si3kInfoStorage::filterLogRecords(QVector<Data::LogPoint>& data) {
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

void Si3kInfoStorage::decimateLogToSize(QVector<Data::LogPoint>& data) {
    const float targetSize = 300.0;
    int decimationRate = qRound(data.size() / targetSize);
    if (decimationRate == 0)
        return;
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
    Logger::logInfo("After decimation: " + std::to_string(data.size()) + " records");
}