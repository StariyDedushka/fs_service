import QtQuick
import QtQuick.Controls
import fs_service.Storage
import fs_service.Services

Item {
    id: root
    Column {
        id: leftSide
        anchors.left: parent.left
        anchors.top: parent.top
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

        Column {
            spacing: 20
            padding: 40

            SnapSlider {
                id: slider
                width: 400
                checkpoints: [2, 8, 15, 25, 30]
                onRangeChanged: (from, to) => label.text = `${from} - ${to}`
            }

            Text {
                id: label
                anchors.horizontalCenter: slider.horizontalCenter
                text: `${slider.from} - ${slider.to}`
            }
        }
        Button {
            id: sendChanges
            text: qsTr("Отправить")
            background: Rectangle {
                anchors.centerIn: parent
                color: "#CCCCCC"
                border.color: "#999999"
                radius: 15
            }
            onClicked: {
                SerialFactory.activeManager().writeAllSettings();

            }
        }
    }



}
