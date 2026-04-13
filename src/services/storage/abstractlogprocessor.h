// abstractlogprocessor.h
#ifndef ABSTRACTLOGPROCESSOR_H
#define ABSTRACTLOGPROCESSOR_H

#include <QVector>
#include "data_structures.h"

/**
 * @brief Абстрактный класс для обработки логов
 *
 * Определяет интерфейс для фильтрации и децимации логов.
 * Конкретные реализации должны предоставлять свою логику.
 */
class AbstractLogProcessor
{
public:
    virtual ~AbstractLogProcessor() = default;

    /**
     * @brief Фильтрация аномалий в данных логов
     * @param data - вектор точек лога (изменяется на месте)
     */
    virtual void filterAnomalies(QVector<Data::LogPoint>& data) = 0;

    /**
     * @brief Децимация (прореживание) данных до целевого размера
     * @param data - вектор точек лога (изменяется на месте)
     * @param targetSize - целевой размер после децимации
     */
    virtual void decimateToSize(QVector<Data::LogPoint>& data, int targetSize = 200) = 0;
};

#endif // ABSTRACTLOGPROCESSOR_H