import QtQuick
import QtQuick.Controls
import fs_service.Services

Item {
    id: root
    property string stepTitle: qsTr("Чтение данных")
    // Backed directly by DeviceStatus.dataReady rather than a local copy -- a local
    // property here used to go permanently stuck true after the first successful
    // download, since nothing in this file ever reset it on disconnect.
    // DeviceStatus.dataReady already resets itself correctly on disconnect/
    // failedToConnect (see resetDeviceStatus()), so binding straight to it removes
    // the bug instead of patching in the missing reset by hand.
    property bool canProceed: DeviceStatus.dataReady

    property bool reading: false

    Connections {
        target: SerialDispatcher
        function onReadingStarted() { root.reading = true }
        function onReadingFinished() { root.reading = false }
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
                text: DeviceStatus.dataReady ? qsTr("Прочитать заново") : qsTr("Прочитать данные с устройства")
                enabled: !root.reading
                onClicked: {
                    SerialDispatcher.downloadData()
                    if (DeviceStatus.modelDevice === "si3k")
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
                color: DeviceStatus.dataReady ? AppTheme.success : AppTheme.textSecondary
                text: {
                    if (DeviceStatus.dataReady)
                        return qsTr("Данные успешно прочитаны.")
                    if (root.reading)
                        return qsTr("Чтение данных...")
                    return qsTr("Данные ещё не прочитаны.")
                }
            }
        }
    }
}
