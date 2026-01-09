import QtQuick
import QtQuick.Controls

Rectangle {
    id: control
    width: 45
    height: 45
    color: "transparent"
    property alias source: icon.source

    // property Item topNeighbor: null
    // anchors.top: topNeighbor ? topNeighbor.bottom : parent.top
    // anchors.topMargin: topNeighbor ? 15 : 20
    // anchors.horizontalCenter: parent.horizontalCenter

    Image {
        id: icon
        anchors.centerIn: parent
        width: parent.width
        height: parent.height
        sourceSize.width: parent.width
        sourceSize.height: parent.height
    }

    MouseArea {
        anchors.fill: parent
        onClicked: control.clicked()
    }

    signal clicked()
}
