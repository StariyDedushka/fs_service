#pragma once
#include "data_structures.h"

    namespace TablePresets {

    // 1. От -20°C до -18°C
    const inline QVector<Data::RowData> m_data_1 = {
        { 1, -40.0, -25.0, 0, Data::RatingType::Sum },
        { 2, -25.0, -20.0, 0, Data::RatingType::Sum },
        { 0, -20.0, -18.0, 0, Data::RatingType::None },      // НОРМА
        { 3, -18.0, 10.0, 1, Data::RatingType::Sum },
        { 4, 10.0, 30.0, 1, Data::RatingType::Sum },
        { 5, 30.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 2. От -18°C до -5°C
    const inline QVector<Data::RowData> m_data_2 = {
        { 1, -40.0, -25.0, 1, Data::RatingType::Sum },
        { 2, -25.0, -18.0, 1, Data::RatingType::Sum },
        { 0, -18.0, -5.0, 0, Data::RatingType::None },       // НОРМА
        { 3, -5.0, 10.0, 1, Data::RatingType::Sum },
        { 4, 10.0, 30.0, 1, Data::RatingType::Sum },
        { 5, 30.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 3. От 2°C до 8°C
    const inline QVector<Data::RowData> m_data_3 = {
        { 1, -40.0, -0.5, 60, Data::RatingType::Single },
        { 2, -0.5, 2.0, 0, Data::RatingType::Sum },
        { 0, 2.0, 8.0, 0, Data::RatingType::None },          // НОРМА
        { 3, 8.0, 20.0, 2880, Data::RatingType::Sum },
        { 4, 20.0, 30.0, 1200, Data::RatingType::Sum },
        { 5, 30.0, 45.0, 600, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 60, Data::RatingType::Single }
    };

    // 4. От 2°C до 15°C
    const inline QVector<Data::RowData> m_data_4 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 2.0, 1, Data::RatingType::Sum },
        { 0, 2.0, 15.0, 0, Data::RatingType::None },         // НОРМА
        { 3, 15.0, 20.0, 1, Data::RatingType::Sum },
        { 4, 20.0, 30.0, 1, Data::RatingType::Sum },
        { 5, 30.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 5. От 2°C до 25°C
    const inline QVector<Data::RowData> m_data_5 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 2.0, 1, Data::RatingType::Sum },
        { 0, 2.0, 25.0, 0, Data::RatingType::None },         // НОРМА
        { 3, 25.0, 30.0, 1, Data::RatingType::Sum },
        { 4, 30.0, 35.0, 1, Data::RatingType::Sum },
        { 5, 35.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 6. От 2°C до 30°C
    const inline QVector<Data::RowData> m_data_6 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 2.0, 1, Data::RatingType::Sum },
        { 0, 2.0, 30.0, 0, Data::RatingType::None },         // НОРМА
        { 3, 30.0, 35.0, 1, Data::RatingType::Sum },
        { 4, 35.0, 40.0, 1, Data::RatingType::Sum },
        { 5, 40.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 7. От 8°C до 15°C
    const inline QVector<Data::RowData> m_data_7 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 8.0, 1, Data::RatingType::Sum },
        { 0, 8.0, 15.0, 0, Data::RatingType::None },         // НОРМА
        { 3, 15.0, 30.0, 1, Data::RatingType::Sum },
        { 4, 30.0, 35.0, 1, Data::RatingType::Sum },
        { 5, 35.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 8. От 8°C до 25°C
    const inline QVector<Data::RowData> m_data_8 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 8.0, 1, Data::RatingType::Sum },
        { 0, 8.0, 25.0, 0, Data::RatingType::None },         // НОРМА
        { 3, 25.0, 30.0, 1, Data::RatingType::Sum },
        { 4, 30.0, 35.0, 1, Data::RatingType::Sum },
        { 5, 35.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 9. От 15°C до 25°C
    const inline QVector<Data::RowData> m_data_9 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 15.0, 1, Data::RatingType::Sum },
        { 0, 15.0, 25.0, 0, Data::RatingType::None },        // НОРМА
        { 3, 25.0, 30.0, 1, Data::RatingType::Sum },
        { 4, 30.0, 35.0, 1, Data::RatingType::Sum },
        { 5, 35.0, 45.0, 1, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 1, Data::RatingType::Sum }
    };

    // 10. Ниже 2°C
    const inline QVector<Data::RowData> m_data_10 = {
        { 1, -40.0, -0.5, 1, Data::RatingType::Sum },
        { 2, -0.5, 2.0, 1, Data::RatingType::Sum },
        { 0, 2.0, 10.0, 0, Data::RatingType::None },         // НОРМА
        { 3, 10.0, 20.0, 0, Data::RatingType::Sum },
        { 4, 20.0, 30.0, 0, Data::RatingType::Sum },
        { 5, 30.0, 45.0, 0, Data::RatingType::Sum },
        { 6, 45.0, 70.0, 0, Data::RatingType::Sum }
    };

    const inline QVector<QVector<Data::RowData>> m_allPresets {
        m_data_1, m_data_2, m_data_3, m_data_4, m_data_5,
        m_data_6, m_data_7, m_data_8, m_data_9, m_data_10
    };
}