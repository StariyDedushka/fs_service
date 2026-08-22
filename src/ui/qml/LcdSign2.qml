import QtQuick

Rectangle {
    id: root
    width: 200
    height: 30
    color: active ? "#000000" : Qt.darker(backlightColor, 1.08)
    property bool active: true
    property color backlightColor: "#0d0d0d"
    property alias contents: contentsText.text
    property alias fontSize: contentsText.font.pixelSize
    Text {
        id: contentsText
        anchors.fill: parent
        text: qsTr("ВНУТРЕННИЙ")
        color: root.backlightColor
        font.pixelSize: 21
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
    }
}
