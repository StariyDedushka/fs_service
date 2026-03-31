import QtQuick
import QtQuick.Controls
import QtMultimedia

Rectangle {
    id: root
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

    SoundEffect {
        id: clickSound
        source: "qrc:/resources/sounds/click1.wav"
        volume: 0.8
    }

    ShaderEffect {
        id: shader
        anchors.fill: icon
        layer.smooth: true
        layer.enabled: true
        layer.textureSize: Qt.size(width * 2, height * 2)

        property variant source: icon
        property color targetColor: "white"
        property real threshold: 0.01


        fragmentShader: "qrc:/shaders/recolor-filter.frag.qsb"
    }

    MouseArea {
        anchors.fill: parent
        onClicked: {
            root.clicked();
            clickSound.play()
        }

        hoverEnabled: true
        onEntered: {
            shader.targetColor = "#CCCCCC"
        }
        onExited: {
            shader.targetColor = "#FFFFFF"
        }
    }

    signal clicked()
}
