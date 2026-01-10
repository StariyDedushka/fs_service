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

    ShaderEffect {
        id: shader
        anchors.fill: icon
        property variant source: icon
        property color newColor: "white"
        property real alphaThreshold: 0.01
        property vector4d colorUniform: Qt.vector4d(
               newColor.r,
               newColor.g,
               newColor.b,
               newColor.a
           )

       property real thresholdUniform: alphaThreshold

        fragmentShader: "qrc:/shaders/colorize.frag.qsb"
    }

    MouseArea {
        anchors.fill: parent
        onClicked: control.clicked()
        hoverEnabled: true
        onEntered: {
            shader.newColor  =  "#CCCCCC"
        }
        onExited: {
            shader.newColor  =  "#FFFFFF"
        }
    }

    signal clicked()
}
