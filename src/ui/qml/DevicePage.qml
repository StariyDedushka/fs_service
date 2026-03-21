import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services

Item {
    id: root

    Row {
        id: mainRow
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 40
        spacing: 30
        Column {
            id: leftSide
            spacing: 20
            width: 350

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
                labelText: "Часовой пояс"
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

        BouncyButton {
            id: sendChanges
            width: 150
            text: qsTr("Записать настройки")
            onClicked: {
                DeviceInfo.storage.setDateTimeNow()
                SerialFactory.activeManager().writeAllSettings();

            }
        }

    }
    }
