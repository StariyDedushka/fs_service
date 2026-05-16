import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Sensors

Item {
    id: root
    FontLoader {
        id: fontLoader
        source: "qrc:/resources/fonts/lcd-4.ttf"
    }
    Rectangle {
        id: background
        color: "#97bf86"
        anchors.fill: parent
    }

    Column {
        id: infoColumn
        anchors.left: parent.left
        anchors.top: parent.top
        width: parent.width / 2; height: parent.height
        spacing: 30

        Label {
            id: temperatureDisplay
            text: DeviceInfo.getMeasurement(Sensors.TemperatureIn)
            font.family: fontLoader.name
            font.weight: fontLoader.font.weight
            font.pointSize: 100
            Connections {
                target: DeviceInfo
                function onMeasurementChanged() {
                    temperatureDisplay.text = DeviceInfo.getMeasurement(Sensors.TemperatureIn)
                }
            }
        }
        Label {
            id : humidityDisplay
            text: DeviceInfo.getMeasurement(Sensors.HumidityIn)
            font.family: fontLoader.name
            font.weight: fontLoader.font.weight
            font.pointSize: 100
            Connections {
                target: DeviceInfo
                function onMeasurementChanged() {
                    humidityDisplay.text = DeviceInfo.getMeasurement(Sensors.HumidityIn)
                }
            }
        }
    }
    Rectangle {
        id: separator
        anchors.margins: 20
        anchors.left: infoColumn.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        height: parent.height; width: 3
        color: "#000000"
    }
    Column {
        id: timeColumn
        anchors.margins: 20
        anchors.left: separator.left
        anchors.top: root.top
        height: 20; width: 120
        property date currentDateTime: DeviceInfo.dateTime
        Label {
            id : timeDisplay
            text: Qt.formatDateTime(timeColumn.currentDateTime, "HH:mm")
            font.family: fontLoader.name
            font.weight: fontLoader.font.weight
            font.pointSize: 40
        }
        Label {
            id : dateDisplay
            text: Qt.formatDateTime(timeColumn.currentDateTime, "dd.MM.yyyy")
            font.family: fontLoader.name
            font.weight: fontLoader.font.weight
            font.pointSize: 30
        }
    }

}