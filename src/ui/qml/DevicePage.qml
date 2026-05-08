import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services
import fs_service.Sensors

Item {
    id: root

        Row {
        id: mainRow
        anchors.centerIn: parent
        anchors.margins: 40
        spacing: 30
        Rectangle {
            id: displayArea
            color: "#C5E8FF"
            implicitHeight: root.height - 60; implicitWidth: 480
            z: -1
            radius: 15
            Column {
                id: leftSide
                spacing: 20
                width: parent.width
                anchors.fill: parent
                anchors.margins: 30
                Text {
                    id: headerDisplay
                    text: qsTr("Прочитанные параметры")
                    color: "#777777"
                    font.pixelSize: 16
                }

                DisplayField {
                id: snDisplay
                labelText: "Серийный номер"
                contentsText: ""
                height: 40
                width: 250
                labelWidth: 160
                Connections {
                    target: DeviceInfo
                    function onSnChanged() {
                    snDisplay.contentsText = DeviceInfo.getSn()
                    }
                }
                }
                DisplayField {
                id: fwDisplay
                labelText: "Версия прошивки"
                height: 40
                width: 250
                labelWidth: 160
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onFwVersionChanged() {
                    fwDisplay.contentsText = DeviceInfo.getFwVersion()
                    }
                }
                }
                DisplayField {
                id: timezoneDisplay
                labelText: qsTr("Часовой пояс")
                labelWidth: 160
                height: 40
                width: 250
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onTimezoneChanged() {
                    timezoneDisplay.contentsText = DeviceInfo.getTimezone()
                    }
                }
                }
                DisplayField {
                id: timeDisplay
                labelText: qsTr("Время")
                labelWidth: 160
                height: 40
                width: 250
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onDateTimeChanged() {
                    timeDisplay.contentsText = DeviceInfo.getDateTime()
                    }
                }
                }
                DisplayField {
                id: delayDisplay
                labelText: qsTr("Задержка, мин.")
                labelWidth: 160
                height: 40
                width: 250
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onStartDelayChanged() {
                    delayDisplay.contentsText = DeviceInfo.getStartDelay()
                    }
                }
                }
                DisplayField {
                id: intervalDisplay
                labelText: qsTr("Интервал, мин.")
                labelWidth: 160
                height: 40
                width: 250
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onIntervalChanged() {
                    intervalDisplay.contentsText = DeviceInfo.getMeasureInterval()
                    }
                }
                }
            }
        }
        Rectangle {
            id: settingsArea
            color: "#C5E8FF"
            implicitHeight: root.height - 60; implicitWidth: 500
            z: -1
            radius: 15
        Column {
            id: controlsCol
            spacing: 20
            width: 450
            anchors.margins: 30
            anchors.fill: parent
            Text {
                id: settingsHeader
                text: qsTr("Настройки")
                color: "#777777"
                font.pixelSize: 16
            }
            LabeledField {
                id: intervalField
                labelText: qsTr("Интервал измерения, мин.")
                fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,4}$/ }
                labelWidth: delayField.labelWidth
            }
            LabeledField {
                id: delayField
                labelWidth: 200
                labelText: qsTr("Задержка, мин.")
                fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,3}$/ }
            }
            Column {
                id: sliderColumn
                spacing: 20
                padding: 40
                property bool humiditySliderEnabled: false

                Connections {
                target: DeviceInfo
                    function onActiveDeviceChanged() {
                        if(DeviceInfo.getModelDevice() === "212")
                            sliderColumn.humiditySliderEnabled = true
                        else
                            sliderColumn.humiditySliderEnabled = false
                    }
                }
                Column {
                    id: temperatureSliderColumn
                    SnapSlider {
                        id: sliderTemperature
                        width: 400
                        property var device
                        checkpoints: [2, 8, 15, 25, 30]
                    }
                    Text {
                        id: labelTemperatureSlider
                        font.pixelSize: 18
                        anchors.horizontalCenter: sliderTemperature.horizontalCenter
                        text: `${sliderTemperature.from} - ${sliderTemperature.to}`
                    }
                }
                Column {
                    id: humiditySliderColumn
                    SnapSlider {
                        id: sliderHumidity
                        width: 400
                        property var device
                        checkpoints: [0, 10, 20, 30, 100]
                    }
                    Text {
                        id: labelHumiditySlider
                        font.pixelSize: 18
                        anchors.horizontalCenter: sliderHumidity.horizontalCenter
                        text: `${sliderHumidity.from} - ${sliderHumidity.to}`
                    }
                }

                BouncyButton {
                    id: sendChanges
                    width: 150
                    text: qsTr("Записать настройки")
                    anchors.horizontalCenter: parent.horizontalCenter
                    onClicked: {
                        DeviceInfo.setDateTimeNow()
                        DeviceInfo.setDateTime(daysField.contents)
                        DeviceInfo.setMeasureInterval(intervalField.contents)
                        DeviceInfo.setControlRange(Sensors.TemperatureIn, sliderTemperature.from, sliderTemperature.to)
                        DeviceInfo.setControlRange(Sensors.HumidityIn, sliderHumidity.from, sliderHumidity.to)
                        DeviceInfo.setStartDelay(delayField.contents)
                        SerialDispatcher.manager.writeAllSettings();
                    }
                }
                LabeledField {
                    id: daysField
                    labelWidth: 200
                    width: 250
                    labelText: qsTr("Дата и время")
                    fieldValidator: RegularExpressionValidator { regularExpression: /[\s\S]*/ }
                    fieldMaxLength: 30

                }
            }
        }
        }
    }
}
