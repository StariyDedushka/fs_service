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
                    contentsText: DeviceInfo.sn
                    height: 40
                    width: 250
                    labelWidth: 160
                }
                DisplayField {
                    id: fwDisplay
                    labelText: "Версия прошивки"
                    height: 40
                    width: 250
                    labelWidth: 160
                    contentsText: DeviceInfo.fwVersion
                }
                DisplayField {
                    id: timeDisplay
                    labelText: qsTr("Время")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: {
                        var dt = DeviceInfo.dateTime
                        var datePart = dt.toLocaleString(Qt.locale(), "dd.MM.yyyy")
                        var timePart = dt.toLocaleString(Qt.locale(), "hh:mm")
                        var offset = DeviceInfo.timezoneShift
                        var sign = offset >= 0 ? "+" : ""
                        return `${datePart} ${timePart} UTC${sign}${offset}`
                    }                }
                DisplayField {
                    id: delayDisplay
                    enabled: DeviceInfo.modelDevice === "si3k"
                    visible: enabled
                    labelText: qsTr("Задержка, мин.")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: DeviceInfo.startDelay.toString()
                }
                DisplayField {
                    id: intervalDisplay
                    enabled: DeviceInfo.modelDevice === "si3k"
                    visible: enabled
                    labelText: qsTr("Интервал, мин.")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: DeviceInfo.measureInterval.toString()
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
                    enabled: DeviceInfo.modelDevice === "si3k"
                    visible: enabled
                    labelText: qsTr("Интервал измерения, мин.")
                    fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,4}$/ }
                    labelWidth: delayField.labelWidth
                }
                LabeledField {
                    id: delayField
                    enabled: DeviceInfo.modelDevice === "si3k"
                    visible: enabled
                    labelWidth: 200
                    labelText: qsTr("Задержка, мин.")
                    fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,3}$/ }
                }
                Column {
                    id: sliderColumn
                    spacing: 20
                    padding: 40

                    TabBar {
                        id: externalSensorBar
                        // only the 212 device has external sensor capabilities
                        enabled: DeviceInfo.modelDevice === "212"

                        visible: enabled
                        height: 40
                        CustomTabButton {
                            id: externalSensorOff
                            btnTextContent: qsTr("Внутренний")
                            onClicked: {
                                // Границы для отображения
                                sliderTemperature.rangeMin = DeviceInfo.getControlRangeLower(Sensors.TemperatureIn)
                                sliderTemperature.rangeMax = DeviceInfo.getControlRangeUpper(Sensors.TemperatureIn)
                                // Левая ручка — мин. граница, правая — макс. граница
                                sliderTemperature.setBothHandles(
                                    DeviceInfo.getControlRangeLower(Sensors.TemperatureIn),
                                    DeviceInfo.getControlRangeUpper(Sensors.TemperatureIn)
                                )

                                sliderHumidity.rangeMin = DeviceInfo.getControlRangeLower(Sensors.HumidityIn)
                                sliderHumidity.rangeMax = DeviceInfo.getControlRangeUpper(Sensors.HumidityIn)
                                sliderHumidity.setBothHandles(
                                    DeviceInfo.getControlRangeLower(Sensors.HumidityIn),
                                    DeviceInfo.getControlRangeUpper(Sensors.HumidityIn)
                                )
                            }
                        }

                        CustomTabButton {
                            id: externalSensorOn
                            btnTextContent: qsTr("Внешний")
                            onClicked: {
                                sliderTemperature.rangeMin = DeviceInfo.getControlRangeLower(Sensors.TemperatureOut)
                                sliderTemperature.rangeMax = DeviceInfo.getControlRangeUpper(Sensors.TemperatureOut)
                                sliderTemperature.setBothHandles(
                                    DeviceInfo.getControlRangeLower(Sensors.TemperatureOut),
                                    DeviceInfo.getControlRangeUpper(Sensors.TemperatureOut)
                                )

                                sliderHumidity.rangeMin = DeviceInfo.getControlRangeLower(Sensors.HumidityOut)
                                sliderHumidity.rangeMax = DeviceInfo.getControlRangeUpper(Sensors.HumidityOut)
                                sliderHumidity.setBothHandles(
                                    DeviceInfo.getControlRangeLower(Sensors.HumidityOut),
                                    DeviceInfo.getControlRangeUpper(Sensors.HumidityOut)
                                )
                            }
                        }
                    }

                    Column {
                        id: temperatureSliderColumn
                        spacing: 20
                        SnapSlider {
                            id: sliderTemperature
                            width: 400
                            threeHandleMode: {
                                var device = DeviceInfo.modelDevice
                                if(device === "212")
                                    return true
                                else return false
                            }

                            checkpoints: [2, 8, 15, 25, 30]
                            onRangeChanged: {
                                if(externalSensorOn.btnChecked === true) {
                                    DeviceInfo.setControlRange(Sensors.TemperatureOut, sliderTemperature.from, sliderTemperature.to)
                                } else {
                                    DeviceInfo.setControlRange(Sensors.TemperatureIn, sliderTemperature.from, sliderTemperature.to)
                                }
                            }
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
                        spacing: 20
                        enabled: DeviceInfo.modelDevice === "si3k" ? false : true
                        visible: enabled

                        SnapSlider {
                            id: sliderHumidity
                            enabled: DeviceInfo.modelDevice === "si3k" ? false : true
                            threeHandleMode: {
                                var device = DeviceInfo.modelDevice
                                if(device === "102")
                                    return false
                                else if(device === "212")
                                    return true
                                else return false
                            }
                            width: 400
                            checkpoints: [20, 30, 50, 65, 80]
                            onRangeChanged: {
                                if(externalSensorOn.btnChecked === true) {
                                    DeviceInfo.setControlRange(Sensors.HumidityOut, sliderHumidity.from, sliderHumidity.to)
                                } else {
                                    DeviceInfo.setControlRange(Sensors.HumidityIn, sliderHumidity.from, sliderHumidity.to)
                                }
                            }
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
                            // Используем свойства для установки значений
                            DeviceInfo.measureInterval = parseInt(intervalField.contents)
                            DeviceInfo.startDelay = parseInt(delayField.contents)
                            SerialDispatcher.manager.writeAllSettings();
                        }
                    }
                }
            }
        }
    }
}