// logprocessor1xx.h
#ifndef LOGPROCESSOR1XX_H
#define LOGPROCESSOR1XX_H

#include "abstractlogprocessor.h"

class LogProcessor1xx : public AbstractLogProcessor
{
public:
    void filterAnomalies(QVector<Data::LogPoint>& data) override;
    void decimateToSize(QVector<Data::LogPoint>& data, int targetSize = 200) override;
};

#endif // LOGPROCESSOR1XX_H