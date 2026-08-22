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

    // App-wide unified look, matching SDCardPage.qml's read button: low-contrast grey
    // at rest, accent blue and borderless when hovered or pressed. Previously an
    // opt-in `accentStyle` toggle existed for "primary action" buttons to look
    // permanently accent-colored; removed since every button now behaves the same way
    // regardless of role, so a separate "primary" look no longer applies.
    readonly property bool activeLook: enabled && (hoverHandler.hovered || root.down)
    property color normalColor: AppTheme.controlIdle
    property color activeColor: AppTheme.accent
    property color normalBorderColor: AppTheme.controlIdleBorder
    property color normalTextColor: AppTheme.textPrimary
    property color activeTextColor: AppTheme.textOnAccent

    contentItem: Text {
        text: root.text
        font: root.font
        color: root.enabled ? (root.activeLook ? root.activeTextColor : root.normalTextColor) : AppTheme.textDisabled
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter

        Behavior on color {
            ColorAnimation { duration: AppTheme.animationFast }
        }
    }

    onClicked: clickSound.play()
    height: 60; width: 140

    scale: root.down ? 0.95 : (hoverHandler.hovered ? 0.97 : 1.0)

    HoverHandler {
        id: hoverHandler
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
        id: back

        color: root.activeLook ? root.activeColor : root.normalColor
        border.color: root.normalBorderColor
        border.width: root.activeLook ? 0 : 1

        radius: AppTheme.radiusControl

        Behavior on color {
            ColorAnimation { duration: AppTheme.animationFast }
        }
        Behavior on border.width {
            NumberAnimation { duration: AppTheme.animationFast }
        }
    }

}
