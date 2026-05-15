import QtQuick
import fs_service.Storage

Item {
    id: root
    property double temperature: {
        return DeviceInfo.temperature
    }

    // Символы для трёх разрядов
    property string digit1: "0"  // десятки
    property string digit2: "0"  // единицы
    property string digit3: "0"  // десятые доли

    // Парсим температуру при изменении
    onTemperatureChanged: {
        // Округляем до одного знака после запятой и форматируем
        var tempStr = temperature.toFixed(1).toString()

        // Разбираем посимвольно
        if (tempStr.length === 4) {
            // Формат "23.7"
            digit1 = tempStr[0]
            digit2 = tempStr[1]
            digit3 = tempStr[3]
        } else if (tempStr.length === 3) {
            digit1 = " "  // пробел вместо ведущего нуля
            digit2 = tempStr[0]
            digit3 = tempStr[2]
        }
    }

    // Три семисегментных дисплея в ряд
    Row {
        spacing: 8
        SevenSegmentDisplay {
            id: display1
            displayChar: root.digit1
            width: 60; height: 100
        }
        SevenSegmentDisplay {
            id: display2
            displayChar: root.digit2 + "." // добавляем точку вручную
            width: 60; height: 100
            // Тут нужна доработка компонента для отображения точки
        }
        SevenSegmentDisplay {
            id: display3
            displayChar: root.digit3
            width: 30; height: 50
        }
    }
}