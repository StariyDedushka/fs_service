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

#endif // DATA_STRUCTURES_H
