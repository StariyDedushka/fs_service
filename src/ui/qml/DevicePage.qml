import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services

Item {
    id: root

    Row {
        id: mainRow
        anchors.top: parent.top
<<<<<<< HEAD
<<<<<<< HEAD
        spacing: 20
        anchors.margins: 30

        DisplayField {
            id: snField
            labelText: "Серийный номер"
            contentsText: ""
            height: 40
            width: 200
            Connections {
                target: DeviceInfo
                function onSnChanged() {
                    snField.contentsText = DeviceInfo.activeStorage().getSn()
                    console.log("Setting sn in interface: " + snField.text);
                }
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
            LabeledField {
                id: intervalField
                labelText: qsTr("Интервал измерения, мин.")
                fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,4}$/ }
                labelWidth: delayField.labelWidth
                onEdited: {
                    DeviceInfo.storage.setMeasureInterval(intervalField.contents)
                }
            }
            LabeledField {
                id: delayField
                labelWidth: 200
                labelText: qsTr("Задержка, мин.")
                fieldValidator: RegularExpressionValidator { regularExpression: /^\d{1,3}$/ }
                onEdited: {
                    DeviceInfo.storage.setStartDelay(delayField.contents)
                }
            }
            Column {
                spacing: 20
                padding: 40

                SnapSlider {
                    id: slider
                    width: 400
                    checkpoints: [2, 8, 15, 25, 30]
                    onRangeChanged: {
                        DeviceInfo.storage.setControlRange("temperature", slider.from, slider.to)
                    }
                }

                Text {
                    id: label
                    font.pixelSize: 18
                    anchors.horizontalCenter: slider.horizontalCenter
                    text: `${slider.from} - ${slider.to}`
                }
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
        }

    }
    }
<<<<<<< HEAD
=======
}
>>>>>>> dev1
