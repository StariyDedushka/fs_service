#ifndef DATA_STRUCTURES_H
#define DATA_STRUCTURES_H
#include <QtCore>
#include <QtQml>


namespace Data {
Q_NAMESPACE
QML_ELEMENT
     // Default member initializers matter here: not every protocol's decoder sets
    // every field (si3k is temperature-only -- single internal sensor, no humidity,
    // no external probe -- so its decodeRecord() never touches tempCOut/humidityIn/
    // humidityOut at all). Without these defaults, an unset field is uninitialized
    // stack/heap garbage, not zero -- confirmed as the cause of the chart's y-axis
    // occasionally showing an astronomically wrong range (~1e13) on si3k data: the
    // garbage tempCOut value was folded into DataBridge::updateValueRanges()'s
    // min/max alongside the real tempCIn readings.
    struct LogPoint {
        QVariantMap parameters;
        quint64 timestamp = 0;
        float tempCIn = 0.0f;
        float humidityIn = 0.0f;
        float tempCOut = 0.0f;
        float humidityOut = 0.0f;
        quint8 amount = 0;
        bool tooCold = false;
        bool tooHot = false;
        bool interpolated = false;
        bool invalid = false;
        bool tooDry = false;
        bool tooHumid = false;
        bool isInspectionPoint = false;
    };
         // qint64, not long -- long is 32-bit on Windows (LLP64) but 64-bit on Linux
         // (LP64), and these hold Unix epoch seconds. This exact narrowing (quint64
         // timestamp -> long) was traced end-to-end as the cause of the Windows-only
         // "1943 to 1943" log date-range display bug -- see docs/claude/
         // windows-epoch-forensics.md.
         struct Inspection {
             qint64 timeStart;
             qint64 timeEnd;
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
