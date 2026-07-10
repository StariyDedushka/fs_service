#pragma once
#include "data_structures.h"

namespace TablePresets {

// Вспомогательная функция для создания записи "только температура" (граница диапазона)
inline TableIntervals::RangeTableEntry makeTempBoundary(double temp) {
    TableIntervals::RangeTableEntry entry;
    entry.index = 404;
    entry.temperature = temp;
    entry.allowedDuration = 404;
    entry.isCumulative = false;
    entry.displayTemperatureOnly = true;
    return entry;
}

// Вспомогательная функция для создания записи "только данные" (интервал)
inline TableIntervals::RangeTableEntry makeDataEntry(int index, int duration, bool cumulative) {
    TableIntervals::RangeTableEntry entry;
    entry.index = index;
    entry.temperature = 404;
    entry.allowedDuration = duration;
    entry.isCumulative = cumulative;
    entry.displayTemperatureOnly = false;
    return entry;
}

// Вспомогательная функция для создания записи "НОРМА"
inline TableIntervals::RangeTableEntry makeNormEntry() {
    TableIntervals::RangeTableEntry entry;
    entry.index = 0;
    entry.temperature = 404;
    entry.allowedDuration = 0;
    entry.isCumulative = false;
    entry.isNorm = true;
    return entry;
}

// 1. норма ниже -18°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_1 = {
    makeTempBoundary(-40.0),  // Только температура (граница)
    makeDataEntry(1, 0, true),// Только данные
    makeTempBoundary(-25.0),  // Только температура (граница)
    makeDataEntry(2, 0, true),// Только данные
    makeTempBoundary(-20.0),  // Только температура (граница)
    makeNormEntry(),          // НОРМА
    makeTempBoundary(-18.0),  // Только температура (граница)
    makeDataEntry(3, 1, true),// Только данные
    makeTempBoundary(10.0),   // Только температура (граница)
    makeDataEntry(4, 1, true),// Только данные
    makeTempBoundary(30.0),   // Только температура (граница)
    makeDataEntry(5, 1, true),// Только данные
    makeTempBoundary(45.0),   // Только температура (граница)
    makeDataEntry(6, 1, true),// Только данные
    makeTempBoundary(70.0)    // Только температура (последняя граница)
};

// 2. норма от -5°C до -18°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_2 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-25.0),
    makeDataEntry(2, 1, true),
    makeTempBoundary(-18.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(-5.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(10.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(30.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 3. норма от 2°C до 8°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_3 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 60, false),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 0, true),
    makeTempBoundary(2.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(8.0),
    makeDataEntry(3, 2880, true),
    makeTempBoundary(20.0),
    makeDataEntry(4, 1200, true),
    makeTempBoundary(30.0),
    makeDataEntry(5, 600, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 60, false),
    makeTempBoundary(70.0)
};

// 4. норма от 2°C до 15°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_4 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(2.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(15.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(20.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(30.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 5. норма от 2°C до 25°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_5 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(2.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(25.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(30.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(35.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 6. норма от 2°C до 30°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_6 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(2.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(30.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(35.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(40.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 7. норма от 8°C до 15°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_7 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(8.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(15.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(30.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(35.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 8. норма от 8°C до 25°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_8 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(8.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(25.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(30.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(35.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 9. норма от 15°C до 25°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_9 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(15.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(25.0),
    makeDataEntry(3, 1, true),
    makeTempBoundary(30.0),
    makeDataEntry(4, 1, true),
    makeTempBoundary(35.0),
    makeDataEntry(5, 1, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 1, true),
    makeTempBoundary(70.0)
};

// 10. норма выше 2°C
const inline QVector<TableIntervals::RangeTableEntry> m_data_10 = {
    makeTempBoundary(-40.0),
    makeDataEntry(1, 1, true),
    makeTempBoundary(-0.5),
    makeDataEntry(2, 1, true),
    makeTempBoundary(2.0),
    makeNormEntry(),          // НОРМА
    makeTempBoundary(10.0),
    makeDataEntry(3, 0, true),
    makeTempBoundary(20.0),
    makeDataEntry(4, 0, true),
    makeTempBoundary(30.0),
    makeDataEntry(5, 0, true),
    makeTempBoundary(45.0),
    makeDataEntry(6, 0, true),
    makeTempBoundary(70.0)
};

const inline QVector<QVector<TableIntervals::RangeTableEntry>> m_allPresets {
    m_data_1, m_data_2, m_data_3, m_data_4, m_data_5,
    m_data_6, m_data_7, m_data_8, m_data_9, m_data_10
};

} // namespace TablePresets