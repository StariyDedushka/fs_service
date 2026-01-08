import QtQuick
import QtQuick.Controls

Rectangle {
    id: control
    width: 60
    height: 60
    color: "transparent"
    property alias source: icon.source

    // Исправлено позиционирование
    property Item topNeighbor: null
    anchors.top: topNeighbor ? topNeighbor.bottom : parent.top
    anchors.topMargin: topNeighbor ? 15 : 20
    anchors.horizontalCenter: parent.horizontalCenter

    Image {
        id: icon
        anchors.centerIn: parent
        width: 32
        height: 32
        sourceSize.width: 32
        sourceSize.height: 32
    }

    MouseArea {
        anchors.fill: parent
        onClicked: control.clicked()
    }

    signal clicked()
}
