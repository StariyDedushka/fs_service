import QtQuick
import QtQuick.Controls

Row {
    id: root
    property alias labelText: label.text
    property alias checked: checkbox.checked
    property alias labelWidth: label.width
    property alias fontSize: label.font.pixelSize
    signal active()
    spacing: 15

    AppCheckBox {
        id: checkbox
        onCheckedChanged: root.active()
    }

    Label {
        id: label
        text: "example"
        font.pixelSize: 16
        color: AppTheme.textPrimary
        anchors.verticalCenter: parent.verticalCenter
    }
}
