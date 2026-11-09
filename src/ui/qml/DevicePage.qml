import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services
import fs_service.Sensors

Item {
    id: root

    // --- Control-range state -----------------------------------------------------
    // True while UI values are being seeded from the device. Seeding must never write
    // back: that was the actual cause of the customer's "device has 5..55 / 15..60 but
    // the report prints 2..30 / 20..65" complaint (R11) -- the old seeding snapped the
    // device's values onto the hardcoded checkpoint scale and wrote the snapped values
    // into the shared DeviceStatus model.
    property bool seedingRanges: false
    // 212 has two independent sensors (tab bar below); 102/si3k have one.
    readonly property bool is212: DeviceStatus.modelDevice === "212"
    readonly property bool externalSelected: externalSensorOn.btnChecked === true
    // 212 stores numeric ranges -> any integer within the sensor's working range.
    // (102 physical limitation: the device stores only flags over fixed boundaries,
    // so its sliders stay checkpoint-based.)
    readonly property real tempFrom: externalSelected ? -30 : -40
    readonly property real tempTo: externalSelected ? 50 : 70
    // "Not controlled" encoding: 212's own -110 sentinel (reference tool FSTool),
    // 102's all-zero control-flags byte.
    readonly property int notControlledValue: is212 ? -110 : 0

    function tempType() { return externalSelected ? Sensors.TemperatureOut : Sensors.TemperatureIn }
    function humidType() { return externalSelected ? Sensors.HumidityOut : Sensors.HumidityIn }
    function rangeDisabled(lower, upper) { return lower === upper }

    function seedControlRanges() {
        seedingRanges = true
        if (is212) {
            const tLo = DeviceStatus.getControlRangeLower(tempType())
            const tHi = DeviceStatus.getControlRangeUpper(tempType())
            const hLo = DeviceStatus.getControlRangeLower(humidType())
            const hHi = DeviceStatus.getControlRangeUpper(humidType())
            controlTempEnabled.checked = !rangeDisabled(tLo, tHi)
            controlHumidityEnabled.checked = !rangeDisabled(hLo, hHi)
            rangeTemp.first.value = controlTempEnabled.checked ? tLo : tempFrom
            rangeTemp.second.value = controlTempEnabled.checked ? tHi : tempTo
            rangeHumidity.first.value = controlHumidityEnabled.checked ? hLo : 0
            rangeHumidity.second.value = controlHumidityEnabled.checked ? hHi : 100
        } else {
            const tLo = DeviceStatus.getControlRangeLower(Sensors.TemperatureIn)
            const tHi = DeviceStatus.getControlRangeUpper(Sensors.TemperatureIn)
            const hLo = DeviceStatus.getControlRangeLower(Sensors.HumidityIn)
            const hHi = DeviceStatus.getControlRangeUpper(Sensors.HumidityIn)
            controlTempEnabled.checked = !rangeDisabled(tLo, tHi)
            controlHumidityEnabled.checked = !rangeDisabled(hLo, hHi)
            sliderTemperature.setBothHandles(tLo, tHi)
            sliderHumidity.setBothHandles(hLo, hHi)
        }
        seedingRanges = false
    }

    function updateTempRange() {
        if (seedingRanges || !is212 || !DeviceStatus.connected)
            return
        DeviceStatus.setControlRange(tempType(), Math.round(rangeTemp.first.value), Math.round(rangeTemp.second.value))
    }

    function updateHumidRange() {
        if (seedingRanges || !is212 || !DeviceStatus.connected)
            return
        DeviceStatus.setControlRange(humidType(), Math.round(rangeHumidity.first.value), Math.round(rangeHumidity.second.value))
    }

    Connections {
        target: DeviceStatus
        function onAllControlRangesRead() { root.seedControlRanges() }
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

                // Factory verification (поверка) date -- read-only, straight from the
                // device. There is deliberately no "Отметить поверку" button any more:
                // the date is factory calibration data, and the old button (plus the
                // implicit write on every "Записать настройки") let a user create
                // unlimited поверки -- the customer's explicit complaint. "Следующая
                // поверка" is the date + 2 years, same as the reference tool.
                DisplayField {
                    id: verificationDateDisplay
                    labelText: qsTr("Дата поверки")
                    labelWidth: 160
                    height: 40
                    width: 250
                    contentsText: DeviceStatus.verificationDateString !== ""
                                  ? DeviceStatus.verificationDateString
                                  : qsTr("нет данных")
                }
                DisplayField {
                    id: nextVerificationDisplay
                    labelText: qsTr("Следующая поверка")
                    labelWidth: 160
                    height: 40
                    width: 250
                    visible: DeviceStatus.nextVerificationDate !== ""
                    contentsText: DeviceStatus.nextVerificationDate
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
                            onClicked: root.seedControlRanges()
                        }

                        CustomTabButton {
                            id: externalSensorOn
                            btnTextContent: qsTr("Внешний")
                            height: 40
                            onClicked: root.seedControlRanges()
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
                                // Combo initialisation (currentIndex 0 at creation) must
                                // not write a fake 2-8 range into DeviceStatus before any
                                // device is connected -- same class of bug as the old
                                // unguarded slider seeding.
                                if (!DeviceStatus.connected) return
                                syncing = true
                                const pair = rangePairs[tempCombo.currentIndex]
                                sliderTemperature.setBothHandles(pair[0], pair[1])
                                DeviceStatus.setControlRange(Sensors.TemperatureIn, pair[0], pair[1])
                                syncing = false
                            }
                        }

                        // 212: free two-handle numeric range, integer step, bounds per
                        // sensor (-40..70 internal / -30..50 external temperature,
                        // 0..100 %Rh). Its protocol stores plain numeric bounds, so
                        // "any digit from the range" is genuinely supported -- the old
                        // hardcoded checkpoints were a UI limitation, not hardware.
                        RangeSlider {
                            id: rangeTemp
                            visible: root.is212
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            from: root.tempFrom
                            to: root.tempTo
                            stepSize: 1
                            snapMode: Slider.SnapAlways
                            first.value: root.tempFrom
                            second.value: root.tempTo
                            // RangeSlider itself has no moved() signal; each handle
                            // (RangeSlider.Handle) does.
                            first.onMoved: root.updateTempRange()
                            second.onMoved: root.updateTempRange()
                        }

                        // 102 / si3k: the device itself only supports the fixed
                        // checkpoint boundaries (102 flags) or is handled the same way
                        // for consistency, so the checkpoint slider stays.
                        SnapSlider {
                            id: sliderTemperature
                            visible: !root.is212
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            threeHandleMode: true
                            checkpoints: [2, 8, 15, 25, 30]
                            onRangeChanged: {
                                if (root.seedingRanges || !DeviceStatus.connected)
                                    return
                                DeviceStatus.setControlRange(Sensors.TemperatureIn,
                                                             sliderTemperature.from,
                                                             sliderTemperature.to)
                                // Reflect the slider's position on the combo too
                                // (tempCombo is only shown for si3k; harmless no-op
                                // on a hidden control otherwise).
                                if (!tempCombo.syncing) {
                                    tempCombo.syncing = true
                                    const idx = tempCombo.rangePairs.findIndex(p => p[0] === from && p[1] === to)
                                    if (idx !== -1) tempCombo.currentIndex = idx
                                    tempCombo.syncing = false
                                }
                            }
                        }

                        // "Отключить контроль" (complaint R7): 212 writes its own
                        // -110 sentinel, 102 writes an all-zero flags byte. Hidden for
                        // si3k, whose disable semantics were never specified.
                        LabeledCheckbox {
                            id: controlTempEnabled
                            visible: DeviceStatus.modelDevice !== "si3k"
                            labelText: qsTr("Контроль температуры")
                            onActive: {
                                if (root.seedingRanges || !DeviceStatus.connected)
                                    return
                                if (root.is212) {
                                    if (checked) root.updateTempRange()
                                    else DeviceStatus.setControlRange(root.tempType(), root.notControlledValue, root.notControlledValue)
                                } else {
                                    if (checked) DeviceStatus.setControlRange(Sensors.TemperatureIn, sliderTemperature.from, sliderTemperature.to)
                                    else DeviceStatus.setControlRange(Sensors.TemperatureIn, 0, 0)
                                }
                            }
                        }

                        Text {
                            id: labelTemperatureSlider
                            font.pixelSize: 18
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: root.is212
                                  ? `${Math.round(rangeTemp.first.value)} - ${Math.round(rangeTemp.second.value)}`
                                  : `${sliderTemperature.from} - ${sliderTemperature.to}`
                        }
                    }

                    Column {
                        id: humiditySliderColumn
                        spacing: 20
                        enabled: DeviceStatus.modelDevice !== "si3k"
                        visible: enabled
                        width: parent.width

                        // 212: free 0..100 %Rh range, step 1 (see the temperature
                        // slider's comment above).
                        RangeSlider {
                            id: rangeHumidity
                            visible: root.is212
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            from: 0
                            to: 100
                            stepSize: 1
                            snapMode: Slider.SnapAlways
                            first.value: 0
                            second.value: 100
                            first.onMoved: root.updateHumidRange()
                            second.onMoved: root.updateHumidRange()
                        }

                        SnapSlider {
                            id: sliderHumidity
                            visible: !root.is212
                            width: 400
                            anchors.horizontalCenter: parent.horizontalCenter
                            threeHandleMode: true
                            checkpoints: [20, 30, 50, 65, 80]
                            onRangeChanged: {
                                if (root.seedingRanges || !DeviceStatus.connected)
                                    return
                                DeviceStatus.setControlRange(Sensors.HumidityIn,
                                                             sliderHumidity.from,
                                                             sliderHumidity.to)
                            }
                        }

                        LabeledCheckbox {
                            id: controlHumidityEnabled
                            visible: DeviceStatus.modelDevice !== "si3k"
                            labelText: qsTr("Контроль влажности")
                            onActive: {
                                if (root.seedingRanges || !DeviceStatus.connected)
                                    return
                                if (root.is212) {
                                    if (checked) root.updateHumidRange()
                                    else DeviceStatus.setControlRange(root.humidType(), root.notControlledValue, root.notControlledValue)
                                } else {
                                    if (checked) DeviceStatus.setControlRange(Sensors.HumidityIn, sliderHumidity.from, sliderHumidity.to)
                                    else DeviceStatus.setControlRange(Sensors.HumidityIn, 0, 0)
                                }
                            }
                        }

                        Text {
                            id: labelHumiditySlider
                            font.pixelSize: 18
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: root.is212
                                  ? `${Math.round(rangeHumidity.first.value)} - ${Math.round(rangeHumidity.second.value)}`
                                  : `${sliderHumidity.from} - ${sliderHumidity.to}`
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
                                    // Writes the date/time to the device immediately
                                    // (used to only stage the value, so the button
                                    // looked dead -- complaint R7).
                                    DeviceStatus.applyDateTimeNow()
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
                                    // Interval/delay only exist for si3k; parsing the
                                    // hidden/empty fields for 102/212 produced NaN and
                                    // overwrote the staged values.
                                    if (DeviceStatus.modelDevice === "si3k") {
                                        const interval = parseInt(intervalField.contents)
                                        const delay = parseInt(delayField.contents)
                                        DeviceStatus.measureInterval = isNaN(interval) ? 1 : interval
                                        DeviceStatus.startDelay = isNaN(delay) ? 15 : delay
                                    }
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