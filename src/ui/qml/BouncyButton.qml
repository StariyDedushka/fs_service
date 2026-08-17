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

    // Opt-in accent styling for a page's primary action button. Left false, the button
    // keeps its original neutral white look unchanged (used by the setup wizard).
    property bool accentStyle: false
    property color normalColor: accentStyle ? AppTheme.accent : "#ffffff"
    property color hoverColor: accentStyle ? AppTheme.accentDark : "#eeeeee"
    property color pressedColor: accentStyle ? AppTheme.accentDark : "#bbbbbb"
    property color normalBorderColor: accentStyle ? AppTheme.accent : "#bbbbbb"
    property color hoverBorderColor: accentStyle ? AppTheme.accentDark : "#bbbbbb"
    property color pressedBorderColor: accentStyle ? AppTheme.accentDark : "#999999"
    property color textColor: accentStyle ? "#ffffff" : "black"

    contentItem: Text {
        text: root.text
        font: root.font
        color: root.enabled ? root.textColor : "#aaaaaa"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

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
                back.color = root.hoverColor
                back.border.color = root.hoverBorderColor
                back.border.width = 2
                root.scale = 0.97
            } else if(root.down) {
                back.color = root.pressedColor
                back.border.color = root.pressedBorderColor
                back.border.width = 1
                root.scale = 0.95
            } else {
                back.color = root.normalColor
                back.border.color = root.normalBorderColor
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

        color: root.normalColor
        border.color: root.normalBorderColor
        border.width: 1

        radius: AppTheme.radiusControl
    }

}