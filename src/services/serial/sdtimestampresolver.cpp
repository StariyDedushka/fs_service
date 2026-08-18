// sdtimestampresolver.cpp
#include "sdtimestampresolver.h"
#include <QDate>
#include <QDateTime>
#include <QTime>

namespace {

struct ServiceTime {
    bool valid = false;
    QDateTime time;
};

// Ported directly from FilePoint.cs's ServicePoint constructor.
ServiceTime decodeServicePoint(const uint8_t data[6])
{
    ServiceTime st;
    int minuteInDay = data[5] | ((data[4] & 0x07) << 8);
    int daySince2015 = (data[4] >> 3) | (data[3] << 5) | ((data[2] & 0x07) << 11);

    QDateTime base(QDate(2015, 1, 1), QTime(0, 0, 0));
    st.time = base.addDays(daySince2015).addSecs(minuteInDay * 60);
    st.valid = true;
    return st;
}

} // namespace

SdTimestampResolver::Result SdTimestampResolver::resolve(const QByteArray &blockStream)
{
    Result result;

    ServiceTime lastService;
    int dataPointCounter = 0;

    for (qsizetype i = 0; i + 6 <= blockStream.size(); i += 6) {
        uint8_t block[6];
        for (int j = 0; j < 6; ++j)
            block[j] = static_cast<uint8_t>(blockStream[i + j]);

        uint8_t nibble = block[0] >> 4;
        if (nibble == 2 || nibble == 3) {
            lastService = decodeServicePoint(block);
            dataPointCounter = 0;
            ServiceAnchor anchor;
            anchor.blockIndex = static_cast<int>(i / 6);
            anchor.epochSeconds = lastService.time.toSecsSinceEpoch();
            result.serviceAnchors.append(anchor);
        } else if (nibble == 1) {
            Resolved r;
            if (lastService.valid) {
                r.valid = true;
                r.epochSeconds = lastService.time.addSecs(dataPointCounter * 60).toSecsSinceEpoch();
            }
            result.dataPoints.append(r);
            ++dataPointCounter;
        }
        // Any other nibble shouldn't occur here — SdLogExtractor only ever passes
        // nibble 1/2/3 blocks into blockStream — but if it somehow did, it's neither a
        // DataPoint nor a ServicePoint, so it's simply not counted either way.
    }

    return result;
}
