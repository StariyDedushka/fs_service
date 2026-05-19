import QtQuick

Rectangle {
    id: root
    width: 200
    height: 30
    color: "transparent"
    property bool active: true
    property color backlightColor: "#0d0d0d"
    property alias contents: contentsText.text
    property alias fontSize: contentsText.font.pointSize
    border.color: active ? "#000000" : Qt.darker(backlightColor, 1.08)
    border.width: 2
    Text {
        id: contentsText
        anchors.fill: parent
        text: qsTr("ВНУТРЕННИЙ")
        color: root.active ? "#000000" : Qt.darker(root.backlightColor, 1.08)
        font.pointSize: 16
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
    }
}
