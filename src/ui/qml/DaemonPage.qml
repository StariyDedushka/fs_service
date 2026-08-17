import QtQuick
import fs_service.Storage

Item {
    id: root

    Rectangle {
        id: background
        width: root.width - root.width * 0.05; height: root.height - root.height * 0.05
        anchors.centerIn: parent
        color: AppTheme.surfaceMuted
        radius: AppTheme.radiusCard

        Rectangle {
            id: rectLeft
            width: 500
            radius: AppTheme.radiusCard
            border.width: 1
            border.color: AppTheme.surfaceAltBorder
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 15
            color: AppTheme.surfaceAlt

            DaemonReportSettingsForm {
                id: columnLeft
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: 20
            }

        }

    }
}
