import QtQuick
import QtQuick.Controls

Item {
id: helpPage
    Rectangle {
        anchors.fill: parent
        color: AppTheme.surfaceMuted

        Text {
            anchors.centerIn: parent
            text: "Помощь"
            font.pixelSize: 24
            color: AppTheme.textPrimary
        }
    }
}
