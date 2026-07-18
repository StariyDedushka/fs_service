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
            anchors.verticalCenter: contentsArea.verticalCenter
            text: "placeholder"
        }
        Rectangle {
            id: contentsArea
            color: "#FFFFFF"
            height: root.height
            width: root.width
            border.color: "#999999"
            radius: 8
            Text {
                id: contents
                font.pointSize: 14
                anchors.centerIn: parent
                text: "placeholder"
            }
        }

    }
}
