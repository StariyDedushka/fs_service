import QtQuick
import QtQuick.Controls
import fs_service.Services

Item {
    id: root
    property string stepTitle: qsTr("Чтение данных")
    property bool canProceed: dataReceived

    property bool dataReceived: false
    property bool reading: false

    Connections {
        target: SerialDispatcher
        function onReadingStarted() { root.reading = true }
        function onReadingFinished() { root.reading = false }
        function onLogsReadFinished() { root.dataReceived = true }
        function onFailedToConnect() { root.reading = false }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 20
        color: AppTheme.surfaceMuted
        radius: AppTheme.radiusCard

        Column {
            anchors.centerIn: parent
            spacing: 20
            width: parent.width * 0.7

            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 18
                color: AppTheme.textSecondary
                text: qsTr("Прочитайте текущие параметры устройства — они понадобятся как основа для настройки на следующем шаге.")
            }

            BouncyButton {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 260
                height: 55
                text: root.dataReceived ? qsTr("Прочитать заново") : qsTr("Прочитать данные с устройства")
                enabled: !root.reading
                onClicked: {
                    SerialDispatcher.downloadData()
                    Si3kTableGateway.readViolationCounters()
                }
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: root.reading
                width: 40; height: 40
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: 16
                color: root.dataReceived ? AppTheme.success : AppTheme.textSecondary
                text: {
                    if (root.dataReceived)
                        return qsTr("Данные успешно прочитаны.")
                    if (root.reading)
                        return qsTr("Чтение данных...")
                    return qsTr("Данные ещё не прочитаны.")
                }
            }
        }
    }
}
