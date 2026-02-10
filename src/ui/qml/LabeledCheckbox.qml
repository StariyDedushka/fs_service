import QtQuick
import QtQuick.Controls

Row {
    id: root
    property alias labelText: label.text
    property alias checked: checkbox.checked
    property alias labelWidth: label.width
    property alias fontSize: label.font.pixelSize
    signal checked()
    spacing: 15

    Label {
        id: label
        text: "example"
        anchors.verticalCenter: parent.verticalCenter
    }
    CheckBox {
        id: checkbox
        onCheckedChanged: root.checked()
    }
}
