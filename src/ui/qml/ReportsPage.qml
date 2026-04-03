import QtQuick
import QtQuick.Controls
import QtMultimedia
import fs_service.Reports

Item {
    id: root
    BouncyButton {
        id: generateTableBtn
        text: qsTr("Сгенерировать таблицу")
        width: 200
        onClicked: {
            TableExportDispatcher.activeExporter().generateTable()
        }
    }

    Popup {
        id: loadingPopup
        height: 150
        width: 350
        modal: true
        focus: true
        anchors.centerIn: parent
        closePolicy: Popup.NoAutoClose
        property int counter: 0

        onOpened: timeout.start()

        onClosed: { counter = 0 }

        SoundEffect {
            id: reportGeneratedSound
            source: "qrc:/resources/sounds/success.wav"
            volume: 0.8
        }


        Connections {
            target: TableExportDispatcher.activeExporter() // ЗАМЕНИТЬ НА ПРОКСИ СИСТЕМУ
            function onTableGenerated() {
                timeout.start()
                loadingPopup.open()
                reportGeneratedSound.play()
        }

        Timer {
            id: timeout
            onTriggered: {
                loadingPopup.close()
                stop()
            }
            interval: 1500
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
}
}