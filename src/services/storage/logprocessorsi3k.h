// logprocessorsi3k.h
#ifndef LOGPROCESSORSI3K_H
#define LOGPROCESSORSI3K_H

#include "abstractlogprocessor.h"

class LogProcessorSi3k : public AbstractLogProcessor
{
public:
    void filterAnomalies(QVector<Data::LogPoint>& data) override;
    void decimateToSize(QVector<Data::LogPoint>& data, int targetSize = 200) override;
};

#endif // LOGPROCESSORSI3K_H