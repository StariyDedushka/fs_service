import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import fs_service.Services

Item {
    id: root
    property string stepTitle: qsTr("Настройка")
    property bool canProceed: settingsApplied

    property bool settingsApplied: false

    Connections {
        target: DeviceStatus
        function onSettingsWriteFinished(success, failedFields) {
            root.settingsApplied = success
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 15
            color: AppTheme.textSecondary
            text: qsTr("Отредактируйте параметры устройства и нажмите «Записать настройки», чтобы применить их.")
        }

        Flickable {
            id: deviceScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            // DevicePage lays itself out assuming it owns a whole window-sized page
            // (fixed ~1010px-wide two-panel Row); give it at least that much room and
            // let this Flickable pan/scroll when the wizard step area is smaller,
            // instead of letting content (e.g. the write-settings button) get clipped.
            contentWidth: Math.max(width, 1060)
            contentHeight: Math.max(height, 650)

            DevicePage {
                id: embeddedDevicePage
                width: deviceScroll.contentWidth
                height: deviceScroll.contentHeight
            }

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 16
            color: root.settingsApplied ? AppTheme.success : AppTheme.textSecondary
            text: root.settingsApplied
                  ? qsTr("✓ Настройки успешно отправлены на устройство.")
                  : qsTr("Настройки ещё не были записаны на устройство.")
        }
    }
}
