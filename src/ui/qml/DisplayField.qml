import QtQuick

Item {
    id: root
    property alias contentsText: contents.text
    property alias labelText: label.text
    property alias labelWidth: label.width
    property alias rectBorderColor: contentsArea.border.color
    property alias rectColor: contentsArea.color
    property alias rectRadius: contentsArea.radius
    Row {
        spacing: 15
        id: layout
        Text {
            id: label
            width: 120
            font.pixelSize: 16
            color: AppTheme.textSecondary
            anchors.verticalCenter: contentsArea.verticalCenter
            text: "placeholder"
        }
        Rectangle {
            id: contentsArea
            color: AppTheme.surface
            height: root.height
            width: root.width
            border.color: AppTheme.border
            radius: 8
            Text {
                id: contents
                font.pixelSize: 19
                color: AppTheme.textPrimary
                anchors.centerIn: parent
                text: "placeholder"
            }
        }

    }
}
