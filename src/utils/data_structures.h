#ifndef DATA_STRUCTURES_H
#define DATA_STRUCTURES_H
#include <QtCore>
#include <QtQml>

namespace Data {
     struct LogPoint {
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


    enum RatingType {
        Sum,
        Single,
        None
    };
    struct RowData {
        int index;
        double min;
        double max;
        int acceptableTime;
        RatingType ratingType;
    };
    struct RowVisualData {
        QString index;
        QString range;
        QString acceptableTime;
        QString ratingType;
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
        WaitingForStart = 1,
        Sleeping = 3
};
Q_ENUM_NS(DeviceState)
}

#endif // DATA_STRUCTURES_H
