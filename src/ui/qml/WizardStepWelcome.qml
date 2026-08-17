import QtQuick

Item {
    id: root
    property string stepTitle: qsTr("Начало")
    property bool canProceed: true

    Rectangle {
        anchors.fill: parent
        anchors.margins: 20
        color: AppTheme.surfaceMuted
        radius: AppTheme.radiusCard

        Column {
            anchors.centerIn: parent
            spacing: 15
            width: parent.width * 0.7

            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 22
                text: qsTr("Мастер настройки устройства")
            }

            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                color: AppTheme.textSecondary
                font.pixelSize: 15
                text: qsTr("Этот мастер поможет подключиться к устройству, прочитать его текущие параметры, настроить и применить контрольные диапазоны, а также задать параметры автозапуска и формирования отчётов.\n\nНажмите «Далее», чтобы начать.")
            }
        }
    }
}
