import QtQuick
import QtQuick.Controls

Item {
    id: root

    property string text
    property color backlightColor
    property bool backlight: true
    property int fontSize: 12
    property alias hAlignment: displayedText.horizontalAlignment

    implicitWidth: displayedText.implicitWidth
    implicitHeight: displayedText.implicitHeight

    FontLoader {
        id: fontLoader
        source: "qrc:/resources/fonts/Segment7-4Gml.otf"
    }
    property var formatNumber: function (value) {

        var fixedStr = value.toFixed(0)
        if(value < 10)
            return "0" + fixedStr
        else
            return fixedStr
    }

    // Задняя подсветка (неактивные сегменты)
    Label {
        id: backlight
        enabled: root.backlight
        visible: enabled
        anchors.fill: parent
        z: 0
        text: {
            var result = ""
            for(var i = 0; i < root.text.length; ++i) {
                // Пропускаем точку и другие знаки препинания
                if (root.text[i] === '.' || root.text[i] === ',' ||
                    root.text[i] === ':' || root.text[i] === '-' ||
                    root.text[i] === '%' || root.text[i] === '°') {
                    result += root.text[i]  // Оставляем оригинальный символ
                } else {
                    result += "8"  // Заменяем на "8" для подсветки
                }
            }
            return result
        }
        font.family: fontLoader.name
        font.weight: fontLoader.font.weight
        font.pixelSize: root.fontSize
        horizontalAlignment: displayedText.horizontalAlignment
        color: Qt.darker(root.backlightColor, 1.08)
    }

    // Основной текст (активные сегменты)
    Label {
        id: displayedText
        anchors.fill: parent
        z: 1
        text: root.text
        font.family: fontLoader.name
        font.weight: fontLoader.font.weight
        font.pixelSize: root.fontSize
        font.bold: true
        horizontalAlignment: hAlignment
        color: "#000000"
    }
}