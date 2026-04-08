import QtQuick
import QtQuick.Controls
<<<<<<< HEAD
import fs_service.Reports
=======
import QtMultimedia
import fs_service.Reports
import fs_service.Services
import fs_service.Storage
>>>>>>> dev1

Item {
    id: root
    BouncyButton {
        id: generateTableBtn
        text: qsTr("Сгенерировать таблицу")
<<<<<<< HEAD
        onClicked: {
            CsvGenerator.generateTable()
=======
        width: 200
        onClicked: {
            TableExportDispatcher.activeExporter().generateTable()
>>>>>>> dev1
        }
    }

    Popup {
        id: popup
        height: 150
        width: 350
        modal: true
        focus: true
        y: 0
        x: parent.width / 2 - width / 2
        closePolicy: Popup.NoAutoClose
        property int lingerTime: 1500
        opacity: 0

        onOpened: {
            timeout.start()
            opacity = 1.0
            y = parent.height / 2 - height / 2
        }
        Timer {
            id: relocateTimer
            interval: 300
            onTriggered: {
                popup.y = 0
                stop()
                popup.close()
            }
        }

        Timer {
            id: timeout
            onTriggered: {
                popup.y = root.height
                popup.opacity = 0
                stop()
                relocateTimer.start()
            }
            interval: 1500
        }

        Behavior on opacity {
            NumberAnimation {
                duration: 300
                easing: Easing.InOutCubic
            }
        }
        Behavior on y {
            SmoothedAnimation {
                velocity: 400
                easing: Easing.InOutCubic
            }
        }

        SoundEffect {
            id: successSound
            source: "qrc:/resources/sounds/success.wav"
            volume: 0.8
        }

        SoundEffect {
            id: errorSound
            source: "qrc:/resources/sounds/error.wav"
            volume: 0.8
        }


        Connections {
            target: TableExporterProxy
            function onTableGenerated() {
                popup.open()
                successSound.play()
        }
            function onGenerationError() {
                popup.open()
                errorSound.play()
            }
        }

        Rectangle {
            id: contentsRect
            Text {
                id: popupText
                anchors.fill: parent
                font.pointSize: 16
                text: qsTr("Отчёт сформирован успешно!")
            }
        }
    }
    Column {
        id: columnR
        LabeledField {
            id: locationField
            labelText: qsTr("Месторасположение")
            labelWidth: 150
            onEdited: DeviceInfo.storage.setLocation(contents)
        }
        LabeledField {
            id: companyField
            labelText: qsTr("Организация")
            labelWidth: locationField.labelWidth
            onEdited: DeviceInfo.storage.setCompany(contents)
        }
        LabeledField {
            id: responsibleField
            labelText: qsTr("Ответственный")
            labelWidth: locationField.labelWidth
            onEdited: DeviceInfo.storage.setResponsible(contents)
        }
    }
}