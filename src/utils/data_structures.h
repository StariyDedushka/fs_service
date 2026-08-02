#ifndef DATA_STRUCTURES_H
#define DATA_STRUCTURES_H
#include <QtCore>
#include <QtQml>


namespace Data {
Q_NAMESPACE
QML_ELEMENT
     struct LogPoint {
        QVariantMap parameters;
        quint64 timestamp;
        float tempCIn;
        float humidityIn;
        float tempCOut;
        float humidityOut;
        quint8 amount;
        bool tooCold;
        bool tooHot;
        bool interpolated;
        bool invalid;
        bool tooDry;
        bool tooHumid;
        bool isInspectionPoint;
    };
         struct Inspection {
             long timeStart;
             long timeEnd;
         };
     // struct ChartData {


     //     QVector<Data::LogPoint> points;
     //     // QVector<Inspection> inspections;
     // };
}
using ProcessedLogBatch = QVector<Data::LogPoint>;

namespace TableIntervals {
Q_NAMESPACE
QML_ELEMENT

    struct RangeTableEntry {
        int index = 0;
        double temperature = 0.0;
        int allowedDuration = 0;
        bool isCumulative = false;
        bool displayTemperatureOnly = false;
        bool isNorm = false;
    };

    struct RowVisualData {
        QString index;
        QString temperature;
        QString allowedDuration;
        QString isCumulative;
    };

}

namespace TableViolations {
Q_NAMESPACE
QML_ELEMENT

    struct ViolationCounters {
        int violationMinutes = 0;
        int totalMinutes = 0;
    };
    struct RowVisualData {
        QString minutesStreak;
        QString minutesTotal;
        };
}


namespace Sensors {
Q_NAMESPACE
QML_ELEMENT
    enum ReadingType {
        TemperatureIn,
        TemperatureOut,
        HumidityIn,
        HumidityOut,
        Flags
};
Q_ENUM_NS(ReadingType)

}

namespace Device {
Q_NAMESPACE
QML_ELEMENT
    enum DeviceState {
        NOP = 0,
        WaitingForCalibration = 1,
        Sleeping = 3,
        WaitingForMeasurement = 4,
        Measurement = 5,
        Indication = 6,
        Setup = 9,
        Info = 10,
        Pause = 11,
        AdjustTemp = 12,
        Confirmation = 14,
        Connection = 15

};
Q_ENUM_NS(DeviceState)
}


#endif // DATA_STRUCTURES_H
