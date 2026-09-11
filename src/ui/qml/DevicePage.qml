import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services
import fs_service.Sensors

Item {
    id: root

    // Seeds the sliders/combo from the device's actual current control ranges once
    // they've been read -- previously the only way to populate them at all was
    // clicking the (212-only) internal/external tab buttons, so 102 (which has no
    // such tab) never got them seeded from the device and always showed whatever the
    // sliders' own default values happened to be, regardless of the real setting.
    Connections {
        target: DeviceStatus
        function onAllControlRangesRead() {
            // si3k used to be excluded here -- back when its slider was combo-only
            // (4 fixed zones), this seeding wasn't wired in for it and its control-
            // range UI just started at whatever the component's own defaults were,
            // never reflecting the device's actual saved range. Now that si3k's
            // slider is unified with 102/212 (independent handles, same
            // setBothHandles() call), there's no reason left to skip it -- and
            // skipping it was the actual bug, not a deliberate model difference.
            sliderTemperature.rangeMin = DeviceStatus.getControlRangeLower(Sensors.TemperatureIn)
            sliderTemperature.rangeMax = DeviceStatus.getControlRangeUpper(Sensors.TemperatureIn)
            sliderTemperature.setBothHandles(
                DeviceStatus.getControlRangeLower(Sensors.TemperatureIn),
                DeviceStatus.getControlRangeUpper(Sensors.TemperatureIn)
            )

            sliderHumidity.rangeMin = DeviceStatus.getControlRangeLower(Sensors.HumidityIn)
            sliderHumidity.rangeMax = DeviceStatus.getControlRangeUpper(Sensors.HumidityIn)
            sliderHumidity.setBothHandles(
                DeviceStatus.getControlRangeLower(Sensors.HumidityIn),
                DeviceStatus.getControlRangeUpper(Sensors.HumidityIn)
            )
        }
    }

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
                    contentsText: DeviceStatus.sn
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
                    contentsText: DeviceStatus.fwVersion
                }

                DisplayField {
                    id: timeDisplay
                    labelText: qsTr("Время")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: {
                        // deviceDateTime (read-only, only ever set from an actual
                        // device read), not dateTime (the staged edit buffer used
                        // just below by dateTimeInput/setDtNowBtn) -- this field is a
                        // read-only device-info summary, same row as S/N and firmware
                        // version, and shouldn't jump to an unsaved edit either.
                        var dt = DeviceStatus.deviceDateTime
                        var datePart = dt.toLocaleString(Qt.locale(), "dd.MM.yyyy")
                        var timePart = dt.toLocaleString(Qt.locale(), "hh:mm")
                        var offset = DeviceStatus.timezoneShift
                        var sign = offset >= 0 ? "+" : ""
                        return `${datePart} ${timePart} UTC${sign}${offset}`
                    }
                }

                DisplayField {
                    id: delayDisplay
                    enabled: DeviceStatus.modelDevice === "si3k"
                    visible: enabled
                    labelText: qsTr("Задержка, мин.")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: DeviceStatus.startDelay.toString()
                }

                DisplayField {
                    id: intervalDisplay
                    enabled: DeviceStatus.modelDevice === "si3k"
                    visible: enabled
                    labelText: qsTr("Интервал, мин.")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: DeviceStatus.measureInterval.toString()
                }

                // The device protocol has no "set inspection date to X" command — only
                // "record an inspection now" — so this is a read-only display of the
                // most recent recorded inspection plus a button that triggers the real
                // write. Replaces a previous DateInput field whose write path called a
                // storage method that was an empty stub and never did anything.
                DisplayField {
                    id: inspectionDateDisplay
                    labelText: qsTr("Дата поверки")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: LogRepository.lastInspectionDate || qsTr("нет данных")
                }
                BouncyButton {
                    id: markInspectionBtn
                    height: 36
                    width: 250
                    text: qsTr("Отметить поверку")
                    onClicked: {
                        DeviceStatus.writeInspectionDate()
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
                        enabled: DeviceStatus.modelDevice === "si3k"
                        visible: enabled
                        labelText: qsTr("Интервал измерения, мин.")
                        fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,4}$/ }
                        labelWidth: delayField.labelWidth
                        width: parent.width
                    }

                    LabeledField {
                        id: delayField
                        enabled: DeviceStatus.modelDevice === "si3k"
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
                        enabled: DeviceStatus.modelDevice === "212"
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: enabled
                        height: 40

                        CustomTabButton {
                            id: externalSensorOff
                            btnTextContent: qsTr("Внутренний")
                            height: 40
                            onClicked: {
                                sliderTemperature.rangeMin = DeviceStatus.getControlRangeLower(Sensors.TemperatureIn)
                                sliderTemperature.rangeMax = DeviceStatus.getControlRangeUpper(Sensors.TemperatureIn)
                                sliderTemperature.setBothHandles(
                                    DeviceStatus.getControlRangeLower(Sensors.TemperatureIn),
                                    DeviceStatus.getControlRangeUpper(Sensors.TemperatureIn)
                                )

                                sliderHumidity.rangeMin = DeviceStatus.getControlRangeLower(Sensors.HumidityIn)
                                sliderHumidity.rangeMax = DeviceStatus.getControlRangeUpper(Sensors.HumidityIn)
                                sliderHumidity.setBothHandles(
                                    DeviceStatus.getControlRangeLower(Sensors.HumidityIn),
                                    DeviceStatus.getControlRangeUpper(Sensors.HumidityIn)
                                )
                            }
                        }

                        CustomTabButton {
                            id: externalSensorOn
                            btnTextContent: qsTr("Внешний")
                            height: 40
                            onClicked: {
                                sliderTemperature.rangeMin = DeviceStatus.getControlRangeLower(Sensors.TemperatureOut)
                                sliderTemperature.rangeMax = DeviceStatus.getControlRangeUpper(Sensors.TemperatureOut)
                                sliderTemperature.setBothHandles(
                                    DeviceStatus.getControlRangeLower(Sensors.TemperatureOut),
                                    DeviceStatus.getControlRangeUpper(Sensors.TemperatureOut)
                                )

                                sliderHumidity.rangeMin = DeviceStatus.getControlRangeLower(Sensors.HumidityOut)
                                sliderHumidity.rangeMax = DeviceStatus.getControlRangeUpper(Sensors.HumidityOut)
                                sliderHumidity.setBothHandles(
                                    DeviceStatus.getControlRangeLower(Sensors.HumidityOut),
                                    DeviceStatus.getControlRangeUpper(Sensors.HumidityOut)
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
                            // si3k-only -- 102/212 use the free-drag slider alone,
                            // with no discrete-preset combo. See
                            // docs/claude/control-range.md.
                            enabled: DeviceStatus.modelDevice === "si3k"
                            visible: enabled
                            // All C(5,2)=10 possible (lower, upper) pairs from
                            // sliderTemperature's own checkpoints, not just the 4
                            // adjacent ones -- si3k's protocol writes lower/upper as
                            // two independent EEPROM values (see ProtocolSi3k::
                            // buildControlRangeCommands()), not a zone-index
                            // encoding, so every pair here is a real, valid device
                            // setting, matching the slider now allowing the same
                            // independent-handle selection 102/212 already have.
                            readonly property var rangePairs: [
                                [2, 8], [2, 15], [2, 25], [2, 30],
                                [8, 15], [8, 25], [8, 30],
                                [15, 25], [15, 30],
                                [25, 30]
                            ]
                            dataModel: rangePairs.map(p => `${p[0]}-${p[1]}℃`)
                            // Guards against the combo <-> slider mutual-update calls
                            // below re-triggering each other indefinitely.
                            property bool syncing: false
                            onSelectedItemChanged: {
                                if (syncing) return
                                syncing = true
                                const pair = rangePairs[tempCombo.currentIndex]
                                sliderTemperature.setBothHandles(pair[0], pair[1])
                                DeviceStatus.setControlRange(Sensors.TemperatureIn, pair[0], pair[1])
                                syncing = false
                            }
                        }

                        SnapSlider {
                            id: sliderTemperature
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            // Unified across all three models -- si3k's protocol
                            // writes control range as two independent lower/upper
                            // values (confirmed via ProtocolSi3k::
                            // buildControlRangeCommands()), not a zone-index
                            // encoding, so it can represent any handle combination
                            // just as freely as 102/212 already do. See
                            // docs/claude/control-range.md.
                            threeHandleMode: true

                            checkpoints: [2, 8, 15, 25, 30]
                            onRangeChanged: {
                                if(externalSensorOn.btnChecked === true) {
                                    DeviceStatus.setControlRange(Sensors.TemperatureOut, sliderTemperature.from, sliderTemperature.to)
                                } else {
                                    DeviceStatus.setControlRange(Sensors.TemperatureIn, sliderTemperature.from, sliderTemperature.to)
                                    // Reflect the slider's position on the combo too
                                    // -- tempCombo is only shown for si3k, which is
                                    // the only case this branch has any visible
                                    // effect for (harmless no-op on a hidden control
                                    // otherwise).
                                    if (!tempCombo.syncing) {
                                        tempCombo.syncing = true
                                        const idx = tempCombo.rangePairs.findIndex(p => p[0] === from && p[1] === to)
                                        if (idx !== -1) tempCombo.currentIndex = idx
                                        tempCombo.syncing = false
                                    }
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
                        enabled: DeviceStatus.modelDevice !== "si3k"
                        visible: enabled
                        width: parent.width

                        SnapSlider {
                            id: sliderHumidity
                            enabled: DeviceStatus.modelDevice !== "si3k"
                            // Unified with 212 -- same gating expression as
                            // sliderTemperature.threeHandleMode above, both sliders
                            // now share the identical mechanism/model. See
                            // docs/claude/control-range.md.
                            threeHandleMode: DeviceStatus.modelDevice !== "si3k"
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            checkpoints: [20, 30, 50, 65, 80]
                            onRangeChanged: {
                                if(externalSensorOn.btnChecked === true) {
                                    DeviceStatus.setControlRange(Sensors.HumidityOut, sliderHumidity.from, sliderHumidity.to)
                                } else {
                                    DeviceStatus.setControlRange(Sensors.HumidityIn, sliderHumidity.from, sliderHumidity.to)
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
                                color: AppTheme.textPrimary
                                font.pixelSize: 19
                                anchors.horizontalCenter: parent.horizontalCenter
                            }

                            DateTimeInput {
                                id: dateTimeInput
                                anchors.horizontalCenter: parent.horizontalCenter
                                storageObject: DeviceStatus

                                onDateTimeStringChanged: function(formattedString) {
                                    console.log("DateTime string changed:", formattedString)
                                    DeviceStatus.setDateTimeFromString(formattedString)
                                }
                            }

                            BouncyButton {
                                id: setDtNowBtn
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 200
                                height: 50
                                text: qsTr("Установить дату\nи время компьютера")
                                onClicked: {
                                    DeviceStatus.setDateTimeNow()
                                    dateTimeInput.setDate(DeviceStatus.dateTime)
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
                                text: qsTr("Записать настройки")
                                anchors.horizontalCenter: parent.horizontalCenter
                                onClicked: {
                                    DeviceStatus.measureInterval = parseInt(intervalField.contents)
                                    DeviceStatus.startDelay = parseInt(delayField.contents)
                                    DeviceStatus.applyDeviceSettings()
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}