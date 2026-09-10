import QtQuick
import QtQuick.Controls
import fs_service.Services

Item {
    id: root
    property string stepTitle: qsTr("Подключение")
    property bool canProceed: connected

    property bool connected: false
    property bool searching: false
    property string foundType: ""
    property string foundPort: SerialDispatcher.activePort

    Connections {
        target: SerialDispatcher
        function onDeviceFound(type) {
            root.connected = true
            root.searching = false
            root.foundType = type
        }
        function onFailedToConnect() {
            root.connected = false
            root.searching = false
        }
        function onDisconnected() {
            root.connected = false
        }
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
                text: qsTr("Подключите устройство и нажмите кнопку, чтобы начать поиск.")
            }

            BouncyButton {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 220
                height: 55
                text: root.connected ? qsTr("Найти заново") : qsTr("Найти устройство")
                enabled: !root.searching
                onClicked: {
                    root.searching = true
                    root.connected = false
                    // A full multi-protocol scan, not connectToDevice() -- that call
                    // only does a real scan while no protocol has ever been detected
                    // yet in this run. By the time a user reaches the wizard,
                    // m_activeProtocol is very likely already set (MainPage, a prior
                    // wizard attempt, or daemon-launch), which routes connectToDevice()
                    // into a narrow single-protocol reconnect instead of a real search.
                    SerialDispatcher.searchWithAllProtocols()
                }
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: root.searching
                width: 40; height: 40
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: 16
                color: root.connected ? AppTheme.success : AppTheme.textSecondary
                text: {
                    if (root.connected)
                        return qsTr("Устройство найдено: %1 (порт %2)").arg(DeviceStatus.modelDisplayName(root.foundType)).arg(root.foundPort)
                    if (root.searching)
                        return qsTr("Поиск устройства...")
                    return qsTr("Устройство не подключено")
                }
            }
        }
    }
}
