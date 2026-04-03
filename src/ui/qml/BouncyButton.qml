import QtQuick
import QtQuick.Controls
import QtMultimedia

Button {
    id: root

    property bool btnState: false
    readonly property url clickSoundSource: "qrc:/resources/sounds/click1.wav"
    property real soundVolume: 0.7

    height: 60; width: 140
    scale: down ? 0.9 : 1.0

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    Behavior on scale {
        NumberAnimation {
            duration: 100
            easing.type: Easing.InOutBounce
        }
    }

    SoundEffect {
        id: clickSound
        source: root.clickSoundSource
        volume: root.soundVolume
    }

    background: Rectangle {
        color: parent.down ? "#CCCCCC" : "#FFFFFF"
        border.color: "#CCCCCC"
        border.width: 1
        radius: 15
    }

    onClicked: clickSound.play()
}