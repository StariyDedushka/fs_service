import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services
import fs_service.Sensors

Item {
    id: root

    // Always true in the current hardware lineup — was a dead, never-toggled
    // UnifiedInfoStorage property; kept as a local constant rather than
    // reintroducing a C++ property with no writer.
    readonly property bool isInnerSensor: true

    Rectangle {
        id: background
        color: "#97bf86"
        anchors.fill: parent
    }

    Column {
        id: infoColumn
        anchors.right: separator.left
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.rightMargin: 10
        width: parent.width - separator.x; height: parent.height
        spacing: 10

        // Temperature string with a full and decimal positions separated
        Row {
            spacing: 0
            height: 140

            LcdLabel {
                id: temperatureDisplay
                text: formatNumber(Math.floor(DeviceStatus.getMeasurement(Sensors.TemperatureIn)))
                fontSize: 160
                backlightColor: background.color
            }

            Item {
                width: celsiusSign.width
                height: temperatureDisplay.height

                Label {
                    id: celsiusSign
                    text: "°C"
                    color: AppTheme.textPrimary
                    font.pixelSize: 45
                    x: 0
                    y: 0
                }

                LcdLabel {
                    id: temperatureDisplayDecimal
                    fontSize: 70
                    backlightColor: background.color
                    x: -20
                    y: celsiusSign.height + 10
                    text: {
                        var value = DeviceStatus.getMeasurement(Sensors.TemperatureIn)
                        var decimal = Math.round((value - Math.floor(value)) * 10)
                        return "." + decimal
                    }
                }
            }
        }

        Item {
            id: humiditySector
            width: humidityDisplay.width
            height: 150
            LcdLabel {
                id : humidityDisplay
                text: formatNumber(DeviceStatus.getMeasurement(Sensors.HumidityIn))
                fontSize: 160
                hAlignment: Text.AlignRight
                backlightColor: background.color
            }
            Label {
                id : humidityDisplayPercent
                text: "%"
                color: AppTheme.textPrimary
                x: humidityDisplay.width + 10
                y: 50

                font.pixelSize: 60
            }
        }


        Column {
            spacing: 5
            LcdSign1 {
                id: sensorInnerSign
                width: 260; height: 30
                fontSize: 21
                backlightColor: background.color
                contents: qsTr("ВНУТРЕННИЙ")
                active: root.isInnerSensor
            }
            LcdSign1 {
                id: sensorOuterSign
                width: 260; height: 30
                fontSize: 21
                backlightColor: background.color
                contents: qsTr("ВНЕШНИЙ")
                active: !root.isInnerSensor
            }

        }


    }

    Rectangle {
        id: separator
        anchors.margins: 5
        // anchors.left: infoColumn.right
        x: parent.width / 1.9
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        height: parent.height; width: 3
        color: "#000000"
    }

    Column {
        id: timeColumn
        anchors.margins: 10
        anchors.right: root.right
        anchors.top: root.top
        spacing: 10
        // deviceDateTime, not dateTime -- the latter doubles as DevicePage's staged,
        // not-yet-written date/time edit buffer, so binding to it here would make
        // this display jump to an unsaved edit (or "now", from the "set to computer's
        // time" button) instead of showing what the device actually reports.
        property date currentDateTime: DeviceStatus.deviceDateTime

        Row {
            height: 70
            spacing: 3
            LcdLabel {
                id : timeDisplayHours
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.formatDateTime(timeColumn.currentDateTime, "HH")
                fontSize: 70
                backlightColor: background.color
            }
            Label {
                id: colonSeparator
                y: parent.y - 20
                text: ":"
                color: AppTheme.textPrimary
                font.pixelSize: 70
            }

            LcdLabel {
                id : timeDisplayMinutes
                text: Qt.formatDateTime(timeColumn.currentDateTime, "mm")
                anchors.verticalCenter: parent.verticalCenter
                fontSize: 70
                backlightColor: background.color
            }

        }


        LcdLabel {
            id : dateDisplay
            text: Qt.formatDateTime(timeColumn.currentDateTime, "dd.MM.yyyy")
            fontSize: 35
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
            font.pixelSize: 21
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
            anchors.bottom: root.bottom
            anchors.right: root.right
            anchors.rightMargin: 15
            anchors.bottomMargin: 15
            LcdSign2 {
                id: alarmSign
                width: 200; height: 25
                anchors.horizontalCenter: parent.horizontalCenter
                fontSize: 21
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
                fontSize: 21
                backlightColor: background.color
                contents: qsTr("ПАМЯТЬ")
                active: false
            }
            LcdSign2 {
                id: inspectionSign
                width: 160; height: 25
                anchors.horizontalCenter: parent.horizontalCenter
                fontSize: 21
                backlightColor: background.color
                contents: qsTr("ПОВЕРКА")
                active: false
            }
        }


    // Общий обработчик обновления измерений
    Connections {
        target: DeviceStatus
        function onMeasurementChanged() {
            var temp = DeviceStatus.getMeasurement(Sensors.TemperatureIn)

            temperatureDisplay.text = temperatureDisplay.formatNumber(Math.floor(temp))

            var decimal = Math.round((temp - Math.floor(temp)) * 10)
            temperatureDisplayDecimal.text = "." + decimal
            // Humidity
            humidityDisplay.text = humidityDisplay.formatNumber(DeviceStatus.getMeasurement(Sensors.HumidityIn))
            // alarm for when parameters violate norms
            alarmSign.active = DeviceStatus.checkForViolation()
        }
    }

}
