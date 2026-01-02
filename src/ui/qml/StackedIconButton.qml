import QtQuick
import QtQuick.Controls

Button {
    required property StackedIconButton topNeighbor
    y: topNeighbor ? topNeighbor.y + height + 15 : parent + 15

    background: Image {
        required property string source
        width: parent.width
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
    }
}
