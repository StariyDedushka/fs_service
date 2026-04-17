// logprocessorsi3k.cpp
#include "logprocessor.h"

// void LogProcessor::filterAnomalies(QVector<Data::LogPoint>& data)
// {
//     if (data.size() < 7) return;

//     const float MAD_THRESHOLD = 3.5f;      // Порог по MAD (более устойчив чем абсолютный)
//     const float ABS_THRESHOLD = 15.0f;     // Абсолютный порог для явных выбросов
//     const float MIN_VALID_TEMP = -35.0f;   // Мин. возможная температура датчика
//     const float MAX_VALID_TEMP = 60.0f;    // Макс. возможная температура датчика
//     const float ZERO_THRESHOLD = 0.1f;      // Порог для определения "почти нуля"
//     const int windowSize = 7;
//     const int halfWindow = windowSize / 2;

//     QVector<bool> toRemove(data.size(), false);

//     // Первый проход: физические ограничения
//     for (int i = 0; i < data.size(); ++i) {
//         float temp = data[i].tempC;

//         // 1. Явный выход за физические границы датчика
//         if (temp < MIN_VALID_TEMP || temp > MAX_VALID_TEMP) {
//             toRemove[i] = true;
//             continue;
//         }

//         // 2. Подозрительные "почти нули" в контексте
//         if (std::abs(temp) < ZERO_THRESHOLD) {
//             // Проверяем соседей
//             bool hasValidNeighbor = false;
//             float neighborAvg = 0;
//             int count = 0;

//             for (int j = qMax(0, i - 3); j <= qMin(data.size() - 1, i + 3); ++j) {
//                 if (j != i && !toRemove[j]) {
//                     neighborAvg += data[j].tempC;
//                     count++;
//                 }
//             }

//             if (count > 0) {
//                 neighborAvg /= count;
//                 // Если соседи далеки от нуля - это аномалия
//                 if (std::abs(neighborAvg) > 10.0f) {
//                     toRemove[i] = true;
//                     continue;
//                 }
//             }
//         }
//     }

//     // Второй проход: статистическая фильтрация с адаптивным окном
//     for (int i = 0; i < data.size(); ++i) {
//         if (toRemove[i]) continue;

//         // Собираем окно, исключая уже помеченные точки
//         QVector<float> window;
//         window.reserve(windowSize);

//         // Идем влево
//         for (int j = i - 1; j >= 0 && window.size() < halfWindow; --j) {
//             if (!toRemove[j]) window.prepend(data[j].tempC);
//         }

//         // Идем вправо
//         for (int j = i + 1; j < data.size() && window.size() < windowSize - 1; ++j) {
//             if (!toRemove[j]) window.append(data[j].tempC);
//         }

//         // Если окно слишком маленькое - пропускаем
//         if (window.size() < 3) continue;

//         // Добавляем текущую точку для расчета статистик
//         QVector<float> windowWithCurrent = window;
//         windowWithCurrent.append(data[i].tempC);
//         std::sort(windowWithCurrent.begin(), windowWithCurrent.end());

//         // Вычисляем медиану
//         float median = windowWithCurrent[windowWithCurrent.size() / 2];

//         // Вычисляем MAD (Median Absolute Deviation)
//         QVector<float> deviations;
//         for (float val : windowWithCurrent) {
//             deviations.append(std::abs(val - median));
//         }
//         std::sort(deviations.begin(), deviations.end());
//         float mad = deviations[deviations.size() / 2];

//         // Если MAD = 0 (все значения одинаковы), используем абсолютный порог
//         float threshold = (mad > 0.01f) ? MAD_THRESHOLD * mad : ABS_THRESHOLD;

//         // Проверяем отклонение
//         float deviation = std::abs(data[i].tempC - median);

//         if (deviation > threshold || deviation > ABS_THRESHOLD) {
//             // Дополнительная проверка: не является ли это началом тренда?
//             if (i > 0 && i < data.size() - 1) {
//                 float prevDiff = std::abs(data[i].tempC - data[i-1].tempC);
//                 float nextDiff = std::abs(data[i+1].tempC - data[i].tempC);

//                 // Если изменение плавное в обе стороны - возможно это реальный тренд
//                 if (prevDiff < 5.0f && nextDiff < 5.0f) {
//                     continue; // Оставляем точку
//                 }
//             }

//             toRemove[i] = true;
//         }
//     }

//     // Третий проход: интерполяция вместо удаления (опционально)
//     for (int i = 0; i < data.size(); ++i) {
//         if (toRemove[i]) {
//             // Ищем ближайшие валидные точки слева и справа
//             int leftIdx = -1, rightIdx = -1;

//             for (int j = i - 1; j >= 0; --j) {
//                 if (!toRemove[j]) {
//                     leftIdx = j;
//                     break;
//                 }
//             }

//             for (int j = i + 1; j < data.size(); ++j) {
//                 if (!toRemove[j]) {
//                     rightIdx = j;
//                     break;
//                 }
//             }

//             // Интерполируем если нашли обе границы
//             if (leftIdx >= 0 && rightIdx >= 0) {
//                 float leftTemp = data[leftIdx].tempC;
//                 float rightTemp = data[rightIdx].tempC;
//                 qint64 leftTime = data[leftIdx].timestamp;
//                 qint64 rightTime = data[rightIdx].timestamp;
//                 qint64 currentTime = data[i].timestamp;

//                 // Линейная интерполяция
//                 float ratio = float(currentTime - leftTime) / float(rightTime - leftTime);
//                 data[i].tempC = leftTemp + (rightTemp - leftTemp) * ratio;
//                 data[i].tooCold = data[i].tempC < data[i].tooCold; // Пересчет флагов
//                 data[i].tooHot = data[i].tempC > data[i].tooHot;
//             }
//         }
//     }

//     // Удаляем только те точки, которые не удалось интерполировать
//     // (обычно в начале/конце или длинные серии аномалий)
//     for (int i = data.size() - 1; i >= 0; --i) {
//         if (toRemove[i]) {
//             // Проверяем, не интерполировали ли мы уже значение
//             bool wasInterpolated = false;
//             if (i > 0 && i < data.size() - 1) {
//                 if (!toRemove[i-1] && !toRemove[i+1]) {
//                     wasInterpolated = true;
//                 }
//             }

//             if (!wasInterpolated) {
//                 data.removeAt(i);
//             }
//         }
//     }
// }

QVector<Data::LogPoint> LogProcessor::decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval)
{
    QVector<Data::LogPoint> decompressed;
    qint64 currentTime = compressed.first().timestamp;
    float prevTemp = compressed.first().tempC;

    for (const auto& point : compressed) {
        if (!point.interpolated) {
            // Тип 0: повторяющиеся значения
            int count = (point.amount == 0) ? 1 : point.amount;
            for (int i = 0; i < count; ++i) {
                Data::LogPoint p = point;
                p.timestamp = currentTime;
                p.amount = 1;
                decompressed.append(p);
                currentTime += measureInterval * 60;
            }
        } else {
            // Тип 1: линейная интерполяция
            if (point.amount > 0) {
                float step = (point.tempC - prevTemp) / point.amount;
                for (int i = 1; i < point.amount; ++i) {
                    Data::LogPoint p = point;
                    p.tempC = prevTemp + step * i;
                    p.timestamp = currentTime;
                    p.amount = 1;
                    decompressed.append(p);
                    currentTime += measureInterval * 60;
                }
            }
            // Финальная точка
            Data::LogPoint final = point;
            final.timestamp = currentTime;
            final.amount = 1;
            decompressed.append(final);
            currentTime += measureInterval * 60;
        }
        prevTemp = point.tempC;

    }
    // filterAnomalies(decompressed);
    return decompressed;
}

void LogProcessor::scoreRecords(QVector<Data::LogPoint>& data, float minTemp, float maxTemp) {
    for(auto& point : data) {
        point.tempC > maxTemp ? point.tooHot = true : point.tooHot = false;
        point.tempC < minTemp ? point.tooCold = true : point.tooCold = false;
    }
}

void LogProcessor::decimateToSize(QVector<Data::LogPoint>& data, float targetSize)
{
    if (data.size() <= targetSize) return;

    int decimationRate = qRound(static_cast<double>(data.size()) / targetSize);
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
}

float LogProcessor::calculateMinTemperature(const QVector<Data::LogPoint>& data) const {
    float minTemp = data.first().tempC;
    for(auto& point : data) {
        if(point.tempC < minTemp)
            minTemp = point.tempC;
    }
    return minTemp;
}

float LogProcessor::calculateMaxTemperature(const QVector<Data::LogPoint>& data) const {
    float maxTemp = data.first().tempC;
    for(auto& point : data)
        if(point.tempC > maxTemp)
            maxTemp = point.tempC;
    return maxTemp;
}

float LogProcessor::calculateAverageTemperature(const QVector<Data::LogPoint>& data) const {
    float average = 0;
    float sum = 0;
    for(auto& point : data)
        sum += point.tempC;
    average = sum / data.size();
    return average;
}

float LogProcessor::calculateMedianTemperature(const QVector<Data::LogPoint>& data) const {
    return -1;

}

long LogProcessor::calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooHot || point.tooCold)
            time += timeStep;
    return time;
}

long LogProcessor::calculateNormTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data) {
        if(!point.tooHot || point.tooCold)
            time += timeStep;
    }
    return time;
}

long LogProcessor::calculateOverheatTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooHot)
            time += timeStep;
    return time;
}

long LogProcessor::calculateOvercoolTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooCold)
            time += timeStep;
    return time;
}