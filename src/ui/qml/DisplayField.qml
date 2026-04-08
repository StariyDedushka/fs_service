import QtQuick

Item {
    id: root
    property alias contentsText: contents.text
    property alias labelText: label.text
    property alias labelWidth: label.width
    property alias rectBorderColor: contentsArea.border.color
    property alias rectColor: contentsArea.color
    property alias rectRadius: contentsArea.radius
    anchors.margins: 20
    Row {
        spacing: 15
        id: layout
        Text {
            id: label
            height: contentsArea.height
            width: 120
            font.pixelSize: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "placeholder"
        }
        Rectangle {
            id: contentsArea
            color: "#FFFFFF"
            height: root.height
            width: root.width
            border.color: "#999999"
            radius: 15
            Text {
                id: contents
                anchors.centerIn: parent
                text: "placeholder"
            }
        }

    }
}
