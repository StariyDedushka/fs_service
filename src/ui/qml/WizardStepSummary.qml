import QtQuick
import fs_service.Services

Item {
    id: root
    property string stepTitle: qsTr("Готово")
    property bool canProceed: true

    Rectangle {
        anchors.fill: parent
        anchors.margins: 20
        color: AppTheme.surfaceMuted
        radius: AppTheme.radiusCard

        Column {
            anchors.centerIn: parent
            spacing: 12

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: 22
                text: qsTr("Настройка завершена")
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: 15
                color: AppTheme.textSecondary
                text: qsTr("Серийный номер: %1").arg(DeviceStatus.sn)
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: 15
                color: AppTheme.textSecondary
                text: qsTr("Модель устройства: %1").arg(DeviceStatus.modelDisplayName(DeviceStatus.modelDevice))
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: 15
                color: AppTheme.textSecondary
                text: qsTr("Версия прошивки: %1").arg(DeviceStatus.fwVersion)
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                topPadding: 15
                font.pixelSize: 16
                text: qsTr("Нажмите «Готово», чтобы завершить работу мастера.")
            }
        }
    }
}
