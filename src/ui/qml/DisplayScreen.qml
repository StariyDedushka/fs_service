import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Sensors

Item {
    id: root
    Rectangle {
        id: background
        color: "#97bf86"
        anchors.fill: parent
    }

    Column {
        id: infoColumn
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.leftMargin: 60
        width: parent.width / 2; height: parent.height
        spacing: 10

        // Temperature string with a full and decimal positions separated
        Row {
            spacing: 0
            anchors.bottomMargin: 5

            LcdLabel {
                id: temperatureDisplay
                text: formatNumber(Math.floor(DeviceInfo.getMeasurement(Sensors.TemperatureIn)))
                hAlignment: Text.AlignRight
                fontSize: 120
                backlightColor: background.color
            }

            Column {
                anchors.top: parent.top
                anchors.bottom: temperatureDisplay.bottom
                height: temperatureDisplay.height
                LcdLabel {
                    id: celsiusSign
                    text: "°C"
                    fontSize: 35
                    hAlignment: Text.AlignRight
                    backlight: false
                }
                LcdLabel {
                    id: temperatureDisplayDecimal
                    fontSize: 65
                    backlightColor: background.color
                    text: {
                        var value = DeviceInfo.getMeasurement(Sensors.TemperatureIn)
                        var decimal = Math.round((value - Math.floor(value)) * 10)
                        return "." + decimal
                    }
                }
            }
        }

        Row {
        LcdLabel {
            id : humidityDisplay
            text: formatNumber(DeviceInfo.getMeasurement(Sensors.HumidityIn))
            fontSize: 120
            hAlignment: Text.AlignRight
            backlightColor: background.color
        }
        LcdLabel {
            id : humidityDisplayPercent
            text: "%"
            anchors.bottom: humidityDisplay.bottom
            fontSize: 50
            backlight: false
        }

        }
        Column {
            spacing: 5
            LcdSign1 {
                id: sensorInnerSign
                width: 260; height: 30
                fontSize: 16
                backlightColor: background.color
                contents: qsTr("ВНУТРЕННИЙ")
                active: DeviceInfo.isInnerSensor
            }
            LcdSign1 {
                id: sensorOuterSign
                width: 260; height: 30
                fontSize: 16
                backlightColor: background.color
                contents: qsTr("ВНЕШНИЙ")
                active: !DeviceInfo.isInnerSensor
            }

        }


    }

    Rectangle {
        id: separator
        anchors.margins: 5
        anchors.left: infoColumn.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        height: parent.height; width: 3
        color: "#000000"
    }

    Column {
        id: timeColumn
        anchors.margins: 10
        anchors.left: separator.right
        anchors.top: root.top
        spacing: 15
        property date currentDateTime: DeviceInfo.dateTime

        LcdLabel {
            id : timeDisplay
            text: Qt.formatDateTime(timeColumn.currentDateTime, "HH:mm")
            fontSize: 60
            backlightColor: background.color
        }

        LcdLabel {
            id : dateDisplay
            text: Qt.formatDateTime(timeColumn.currentDateTime, "dd.MM.yyyy")
            fontSize: 30
            backlightColor: background.color
        }
        Rectangle {
            id: spacer3
            width: 200; height: 3
            color: Qt.darker(background.color, 1.08)
        }
        Label {
            id: controlLabel
            color: Qt.darker(background.color, 1.08)
            text: qsTr("КОНТРОЛЬ")
            font.pointSize: 16
            anchors.horizontalCenter: spacer3.horizontalCenter
        }
    }
    Column {
        id: controlColumn
        spacing: 20
        anchors.right: root.right
        anchors.top: timeColumn.bottom
        anchors.topMargin: 10
        anchors.bottomMargin: 5
        anchors.rightMargin: 16

        // Контроллер для обеих полосок
        QtObject {
            id: flashController
            property int currentIndex: 0

            property Timer cycleTimer: Timer {
                interval: 1000
                repeat: true
                running: true
                onTriggered: {
                    // Обновляем обе полоски
                    if (flashController.currentIndex < topRepeater.count) {
                        var topItem = topRepeater.itemAt(flashController.currentIndex)
                        var bottomItem = bottomRepeater.itemAt(flashController.currentIndex)
                        if (topItem) topItem.active = !topItem.active
                        if (bottomItem) bottomItem.active = !bottomItem.active
                    }
                    flashController.currentIndex = (flashController.currentIndex + 1) % 4
                }
            }
        }

        // Первая полоска
        Row {
            spacing: 5

            Repeater {
                id: topRepeater
                model: 4

                Rectangle {
                    property bool active: false
                    width: 40
                    height: 12
                    color: "#000000"
                    opacity: active ? 1.0 : 0.0
                }
            }
        }

        // Вторая полоска
        Row {
            spacing: 5

            Repeater {
                id: bottomRepeater
                model: 4

                Rectangle {
                    property bool active: false
                    width: 40
                    height: 12
                    color: "#000000"
                    opacity: active ? 1.0 : 0.0
                }
            }
        }
    }
        Column {
            id: statusColumn
            spacing: 5
            anchors.top: controlColumn.bottom
            anchors.right: root.right
            anchors.topMargin: 30
            anchors.rightMargin: 5
        LcdSign2 {
            id: alarmSign
            width: 200; height: 25
            anchors.horizontalCenter: parent.horizontalCenter
            fontSize: 16
            backlightColor: background.color
            contents: qsTr("ТРЕВОГА")
            active: false
        }
        Rectangle {
            id: spacer2
            width: alarmSign.width + 10; height: 3
            color: Qt.darker(background.color, 1.08)
        }

        LcdSign2 {
            id: memorySign
            width: 160; height: 25
            anchors.horizontalCenter: parent.horizontalCenter
            fontSize: 16
            backlightColor: background.color
            contents: qsTr("ПАМЯТЬ")
            active: false
        }
        LcdSign2 {
            id: verificationSign
            width: 160; height: 25
            anchors.horizontalCenter: parent.horizontalCenter
            fontSize: 16
            backlightColor: background.color
            contents: qsTr("ПОВЕРКА")
            active: false
        }
        }


    // Общий обработчик обновления измерений
    Connections {
        target: DeviceInfo
        function onMeasurementChanged() {
            var temp = DeviceInfo.getMeasurement(Sensors.TemperatureIn)

            temperatureDisplay.text = temperatureDisplay.formatNumber(Math.floor(temp))

            var decimal = Math.round((temp - Math.floor(temp)) * 10)
            temperatureDisplayDecimal.text = "." + decimal
            // Humidity
            humidityDisplay.text = humidityDisplay.formatNumber(DeviceInfo.getMeasurement(Sensors.HumidityIn))
            // alarm for when parameters violate norms
            alarmSign.active = DeviceInfo.checkForViolation()
        }
    }

}
