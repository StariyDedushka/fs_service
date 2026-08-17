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
            color: AppTheme.surfaceAlt
            border.width: 1
            border.color: AppTheme.surfaceAltBorder
            implicitHeight: root.height - 60
            implicitWidth: 480
            z: -1
            radius: AppTheme.radiusCard

            Column {
                id: leftSide
                spacing: 20
                width: parent.width - 60
                x: 30
                y: 30  // Прижимаем к верху

                Text {
                    id: headerDisplay
                    text: qsTr("Прочитанные параметры")
                    color: AppTheme.textSecondary
                    font.pixelSize: AppTheme.fontSectionTitle
                    font.weight: Font.DemiBold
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
                    }
                }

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

                Row {
                    spacing: 15
                    Label {
                        text: qsTr("Дата поверки")
                        width: 160
                        height: 40
                        font.pixelSize: 16
                    }
                    DateInput {
                        id: inspectionDateInput
                        storageObject: DeviceInfo
                        height: 40

                        onDateStringChanged: function(formattedString) {
                            console.log("Inspection DateTime string changed:", formattedString)
                            DeviceInfo.setInspectionDateFromString(formattedString)
                        }
                        Connections {
                            target: DeviceInfo
                            function oninspectionDatesChanged() {
                                inspectionDateInput.setDate(DeviceInfo.InspectionDate)
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            id: settingsArea
            color: AppTheme.surfaceAlt
            border.width: 1
            border.color: AppTheme.surfaceAltBorder
            implicitHeight: root.height - 60
            implicitWidth: 500
            z: -1
            radius: AppTheme.radiusCard

            Flickable {
                id: settingsFlickable
                anchors.fill: parent
                anchors.margins: 10
                contentWidth: settingsColumn.width
                contentHeight: settingsColumn.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: settingsColumn
                    spacing: 20
                    width: settingsArea.width - 20
                    anchors.horizontalCenter: parent.horizontalCenter
                    padding: 20

                    Text {
                        id: settingsHeader
                        text: qsTr("Настройки")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSectionTitle
                        font.weight: Font.DemiBold
                    }

                    LabeledField {
                        id: intervalField
                        enabled: DeviceInfo.modelDevice === "si3k"
                        visible: enabled
                        labelText: qsTr("Интервал измерения, мин.")
                        fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,4}$/ }
                        labelWidth: delayField.labelWidth
                        width: parent.width
                    }

                    LabeledField {
                        id: delayField
                        enabled: DeviceInfo.modelDevice === "si3k"
                        visible: enabled
                        labelWidth: 200
                        labelText: qsTr("Задержка, мин.")
                        fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,3}$/ }
                        width: parent.width
                    }


                    Label {
                        id: sliderColLabel
                        text: qsTr("Контрольные интервалы")
                        color: AppTheme.textPrimary
                        anchors.horizontalCenter: parent.horizontalCenter
                        font.pixelSize: AppTheme.fontSectionTitle
                        font.weight: Font.DemiBold
                    }

                    TabBar {
                        id: externalSensorBar
                        enabled: DeviceInfo.modelDevice === "212"
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: enabled
                        height: 40

                        CustomTabButton {
                            id: externalSensorOff
                            btnTextContent: qsTr("Внутренний")
                            height: 40
                            onClicked: {
                                sliderTemperature.rangeMin = DeviceInfo.getControlRangeLower(Sensors.TemperatureIn)
                                sliderTemperature.rangeMax = DeviceInfo.getControlRangeUpper(Sensors.TemperatureIn)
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
                            height: 40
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
                        width: parent.width
                        CustomComboBox {
                            id: tempCombo
                            width: 250
                            height: 30
                            enabled: DeviceInfo.modelDevice !== "212"
                            visible: enabled
                            dataModel: ["2-8℃", "8-15℃", "15-25℃", "25-30℃"]
                            onSelectedItemChanged: {
                                switch(tempCombo.currentIndex) {
                                case 0:
                                    DeviceInfo.setControlRange(Sensors.TemperatureIn, 2, 8)
                                    break
                                case 1:
                                    DeviceInfo.setControlRange(Sensors.TemperatureIn, 8, 15)
                                    break
                                case 2:
                                    DeviceInfo.setControlRange(Sensors.TemperatureIn, 15, 25)
                                    break
                                case 3:
                                    DeviceInfo.setControlRange(Sensors.TemperatureIn, 25, 30)
                                    break
                                }
                            }
                        }

                        SnapSlider {
                            id: sliderTemperature
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            threeHandleMode: DeviceInfo.modelDevice === "212"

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
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: `${sliderTemperature.from} - ${sliderTemperature.to}`
                        }
                    }

                    Column {
                        id: humiditySliderColumn
                        spacing: 20
                        enabled: DeviceInfo.modelDevice !== "si3k"
                        visible: enabled
                        width: parent.width

                        SnapSlider {
                            id: sliderHumidity
                            enabled: DeviceInfo.modelDevice !== "si3k"
                            threeHandleMode: {
                                var device = DeviceInfo.modelDevice
                                if(device === "102")
                                    return false
                                else if(device === "212")
                                    return true
                                else return false
                            }
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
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
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: `${sliderHumidity.from} - ${sliderHumidity.to}`
                        }
                    }

                    Rectangle {
                        id: spacer
                        width: parent.width
                        height: 2
                        color: AppTheme.surfaceAltBorder
                    }
                    // Нижний ряд с датой/временем и кнопкой отправки
                    Row {
                        id: bottomRow
                        width: parent.width
                        spacing: 20

                        // Левая часть - дата и время
                        Column {
                            id: dateTimeColumn
                            spacing: 10
                            width: parent.width * 0.55

                            Label {
                                text: qsTr("Дата и время")
                                font.pointSize: 14
                                anchors.horizontalCenter: parent.horizontalCenter
                            }

                            DateTimeInput {
                                id: dateTimeInput
                                anchors.horizontalCenter: parent.horizontalCenter
                                storageObject: DeviceInfo

                                onDateTimeStringChanged: function(formattedString) {
                                    console.log("DateTime string changed:", formattedString)
                                    DeviceInfo.setDateTimeFromString(formattedString)
                                }
                            }

                            BouncyButton {
                                id: setDtNowBtn
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 200
                                height: 50
                                text: qsTr("Установить дату\nи время компьютера")
                                onClicked: {
                                    DeviceInfo.setDateTimeNow()
                                    dateTimeInput.setDate(DeviceInfo.dateTime)
                                }
                            }
                        }

                        // Правая часть - кнопка отправки
                        Column {
                            id: sendButtonColumn
                            width: parent.width * 0.45
                            anchors.verticalCenter: parent.verticalCenter

                            BouncyButton {
                                id: sendChanges
                                width: 140
                                height: 60
                                accentStyle: true
                                text: qsTr("Записать настройки")
                                anchors.horizontalCenter: parent.horizontalCenter
                                onClicked: {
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
    }
}