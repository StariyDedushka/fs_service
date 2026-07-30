import QtQuick
import QtQuick.Controls
import QtMultimedia

Button {
    id: root

    property int btnState: 0
    readonly property url clickSoundSource: "qrc:/resources/sounds/click1.wav"
    property alias topLeftRadius: back.topLeftRadius
    property alias topRightRadius: back.topRightRadius
    property alias bottomLeftRadius: back.bottomLeftRadius
    property alias bottomRightRadius: back.bottomRightRadius
    property real soundVolume: 0.7

    onClicked: {
        onTouch()
        clickSound.play()
    }
    height: 60; width: 140

    HoverHandler {
        id: hoverHandler
        cursorShape: Qt.PointingHandCursor
        onHoveredChanged: root.onTouch()
    }
        function onTouch() {
            if(hoverHandler.hovered && !root.down) {
                back.color = "#eeeeee"
                back.border.color = "#bbbbbb"
                back.border.width = 2
                root.scale = 0.97
            } else if(root.down) {
                back.color = "#bbbbbb"
                back.border.color = "#999999"
                back.border.width = 1
                root.scale = 0.95
            } else {
                back.color = "#ffffff"
                back.border.color = "#cccccc"
                back.border.width = 1
                root.scale = 1
            }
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
        id: back

        color: "#ffffff"
        border.color: "#bbbbbb"
        border.width: 1

        radius: 15
    }

}