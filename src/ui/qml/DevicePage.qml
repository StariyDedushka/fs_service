import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services

Item {
    id: root
<<<<<<< HEAD

    Row {
        id: mainRow
        anchors.top: parent.top
<<<<<<< HEAD
<<<<<<< HEAD
        spacing: 20
        anchors.margins: 30
=======
>>>>>>> dev1

        Row {
        id: mainRow
        // anchors.top: parent.top
        // anchors.left: parent.left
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
<<<<<<< HEAD
        }
        }
        DisplayField {
            id: fwField
            labelText: "Версия прошивки"
            height: 40
            width: 200
            contentsText: ""
            Connections {
                target: DeviceInfo
                function onFwVersionChanged() {
                    fwField.contentsText = DeviceInfo.activeStorage().getFwVersion()
                    console.log("Setting firmware version in interface: " + fwField.text);
                }
        }
        }
        DisplayField {
            id: timezoneField
            labelText: "Часовой пояс устройства"
            height: 40
            width: 200
            contentsText: ""
            Connections {
                target: DeviceInfo
                function onTimezoneChanged() {
                    timezoneField.contentsText = DeviceInfo.activeStorage().getTimezone()
                    console.log("Setting timezone in interface: " + timezoneField.text);
                }
        }
        }
        DisplayField {
            id: delayField
            labelText: "Задержка перед измерением, мин."
            height: 40
            width: 200
            contentsText: ""
            Connections {
                target: DeviceInfo
                function onTimezoneChanged() {
                    delayField.contentsText = DeviceInfo.activeStorage().getStartDelay()
                }
        }
        }

        DisplayField {
            id: intervalField
            labelText: "Интервал измерений, мин."
            height: 40
            width: 200
            contentsText: ""
            Connections {
                target: DeviceInfo
                function onTimezoneChanged() {
                    intervalField.contentsText = DeviceInfo.activeStorage().getMeasureInterval()
                }
        }
        }

=======
        anchors.left: parent.left
        anchors.margins: 40
        spacing: 30
>>>>>>> dev1
=======
        anchors.left: parent.left
        anchors.margins: 40
        spacing: 30
>>>>>>> dev1
        Column {
            id: leftSide
            spacing: 20
            width: 350

            DisplayField {
                id: snDisplay
                labelText: "Серийный номер"
                contentsText: ""
                height: 40
                width: 200
                Connections {
                    target: DeviceInfo
                    function onSnChanged() {
                        snDisplay.contentsText = DeviceInfo.activeStorage().getSn()
                    }
            }
            }
            DisplayField {
                id: fwDisplay
                labelText: "Версия прошивки"
                height: 40
                width: 200
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onFwVersionChanged() {
                        fwDisplay.contentsText = DeviceInfo.activeStorage().getFwVersion()
                    }
            }
            }
            DisplayField {
                id: timezoneDisplay
                labelText: qsTr("Часовой пояс")
                height: 40
                width: 200
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onTimezoneChanged() {
                        timezoneDisplay.contentsText = DeviceInfo.activeStorage().getTimezone()
                    }
            }
            }
            DisplayField {
                id: delayDisplay
                labelText: qsTr("Задержка, мин.")
                height: 40
                width: 200
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onStartDelayChanged() {
                        delayDisplay.contentsText = DeviceInfo.activeStorage().getStartDelay()
                    }
            }
            }
            DisplayField {
                id: intervalDisplay
                labelText: qsTr("Интервал, мин.")
                height: 40
                width: 200
                contentsText: ""
                Connections {
                    target: DeviceInfo
                    function onIntervalChanged() {
                        intervalDisplay.contentsText = DeviceInfo.activeStorage().getMeasureInterval()
                    }
            }
            }

<<<<<<< HEAD
        }
        Column {
            id: controlsCol
            spacing: 20
            width: 450
=======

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
                    snDisplay.contentsText = DeviceInfo.storage.getSn()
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
                    fwDisplay.contentsText = DeviceInfo.storage.getFwVersion()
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
                    timezoneDisplay.contentsText = DeviceInfo.storage.getTimezone()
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
                    delayDisplay.contentsText = DeviceInfo.storage.getStartDelay()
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
                    intervalDisplay.contentsText = DeviceInfo.storage.getMeasureInterval()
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
>>>>>>> dev1
            LabeledField {
                id: intervalField
                labelText: qsTr("Интервал измерения, мин.")
                fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,4}$/ }
                labelWidth: delayField.labelWidth
<<<<<<< HEAD
                onEdited: {
                    DeviceInfo.storage.setMeasureInterval(intervalField.contents)
                }
=======
>>>>>>> dev1
            }
            LabeledField {
                id: delayField
                labelWidth: 200
                labelText: qsTr("Задержка, мин.")
                fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,3}$/ }
<<<<<<< HEAD
                onEdited: {
                    DeviceInfo.storage.setStartDelay(delayField.contents)
                }
=======
>>>>>>> dev1
            }
            Column {
                spacing: 20
                padding: 40

                SnapSlider {
                    id: slider
                    width: 400
<<<<<<< HEAD
                    checkpoints: [2, 8, 15, 25, 30]
                    onRangeChanged: {
                        DeviceInfo.storage.setControlRange("temperature", slider.from, slider.to)
                    }
                }

=======
                    checkpoints: {
                        if(DeviceInfo.storage) {
                            var device = DeviceInfo.storage.getModelDevice()
                            if(device === "si3k")
                                return [2, 8, 15, 25, 30]
                            else if(device === "1xx")
                                return [1, 2]
                            else if(device === "2xx")
                                return [1, 2]
                            else return [1, 2]
                        } else {
                            return [1, 2, 3]
                        }
                    }
                }
>>>>>>> dev1
                Text {
                    id: label
                    font.pixelSize: 18
                    anchors.horizontalCenter: slider.horizontalCenter
                    text: `${slider.from} - ${slider.to}`
                }
<<<<<<< HEAD
            }
        }
=======
        }
        Column {
            id: controlsCol
            spacing: 20
            width: 450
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
                spacing: 20
                padding: 40

                SnapSlider {
                    id: slider
                    width: 400
                    checkpoints: [2, 8, 15, 25, 30]
                }
                Text {
                    id: label
                    font.pixelSize: 18
                    anchors.horizontalCenter: slider.horizontalCenter
                    text: `${slider.from} - ${slider.to}`
                }
            }
            }
>>>>>>> dev1

        BouncyButton {
            id: sendChanges
            width: 150
            text: qsTr("Записать настройки")
            onClicked: {
                DeviceInfo.storage.setDateTimeNow()
<<<<<<< HEAD
=======
                DeviceInfo.storage.setMeasureInterval(intervalField.contents)
                DeviceInfo.storage.setControlRange("temperature", slider.from, slider.to)
                DeviceInfo.storage.setStartDelay(delayField.contents)
>>>>>>> dev1
                SerialFactory.activeManager().writeAllSettings();

            }
=======
                BouncyButton {
                    id: sendChanges
                    width: 150
                    text: qsTr("Записать настройки")
                    anchors.horizontalCenter: parent.horizontalCenter
                    onClicked: {
                        DeviceInfo.storage.setDateTimeNow()
                        DeviceInfo.storage.setMeasureInterval(intervalField.contents)
                        DeviceInfo.storage.setControlRange("temperature", slider.from, slider.to)
                        DeviceInfo.storage.setStartDelay(delayField.contents)
                        SerialDispatcher.manager.writeAllSettings();
                    }
                }
            }
        }
>>>>>>> dev1
        }

    }
<<<<<<< HEAD
    }
<<<<<<< HEAD
=======
=======
>>>>>>> dev1
}
>>>>>>> dev1
