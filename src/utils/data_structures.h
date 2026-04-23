#ifndef DATA_STRUCTURES_H
#define DATA_STRUCTURES_H
#include <QtCore>

namespace Data {
     struct LogPoint {
        quint64 timestamp;
        float tempC;
        float humidity;
        quint8 amount;
        bool tooCold;
        bool tooHot;
        bool interpolated;
        bool invalid;
    };
}

namespace Sensors {
    enum ReadingType {
        TemperatureIn,
        TemperatureOut,
        HumidityIn,
        HumidityOut,
        Flags
        };
}

#endif // DATA_STRUCTURES_H
