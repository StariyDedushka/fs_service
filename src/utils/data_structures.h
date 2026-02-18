#ifndef DATA_STRUCTURES_H
#define DATA_STRUCTURES_H
#include <QtCore>

namespace Data {
     struct LogPoint {
        qint16 tempDeci;
        float  tempC;
        quint8 typ;
        quint8 amount;
        bool outofbounds;
    };
}

#endif // DATA_STRUCTURES_H
