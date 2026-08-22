import QtQuick
import fs_service.Storage

Item {
    id: root
    property string stepTitle: qsTr("Отчёты")
    property bool canProceed: true

    Rectangle {
        anchors.fill: parent
        anchors.margins: 20
        color: AppTheme.wizardPanelAccent
        radius: AppTheme.radiusCard

        Column {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 15

            Text {
                color: AppTheme.textPrimary
                font.pixelSize: 18
                text: qsTr("Автозапуск и отчёты")
            }

            DaemonReportSettingsForm {
                id: reportSettingsForm
            }
        }
    }
}
