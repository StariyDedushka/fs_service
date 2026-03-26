import QtQuick
import QtQuick.Controls

Button {
    id: root
    property bool btnState: false
    height: 60; width: 140
    scale: down ? 0.9 : 1.0

    Behavior on scale {
        NumberAnimation {
            duration: 100
            easing.type: Easing.InOutBounce
        }
    }

    background: Rectangle {
        color: parent.down ? "#CCCCCC" : "#FFFFFF"
        border.color: "#CCCCCC"
        border.width: 1
        radius: 15
    }
}
