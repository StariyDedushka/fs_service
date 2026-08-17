import QtQuick
import QtQuick.Controls

Row {
    id: root
    property alias labelText: label.text
    property alias checked: checkbox.checked
    property alias labelWidth: label.width
    property alias fontSize: label.font.pixelSize
    property alias checkboxScale: checkbox.scale
    signal active()
    spacing: 15

    CheckBox {
        id: checkbox
        onCheckedChanged: root.active()
        scale: 1.5
    }

    Label {
        id: label
        text: "example"
        font.pixelSize: 16
        color: AppTheme.textPrimary
        anchors.verticalCenter: parent.verticalCenter
    }
}
