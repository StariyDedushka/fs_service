import QtQuick
import QtQuick.Controls

// Reusable transient status popup (success/failure), auto-dismissing after a few
// seconds. Visual style matches MainPage.qml's loadingPopup "card" (AppTheme.surface
// background, AppTheme.border outline, AppTheme.radiusCard corners). background is
// explicitly transparent rather than left at the style default -- the same fix
// applied to loadingPopup, see its own comment for why (a black border/rectangle
// showed up around it specifically on Windows).
Popup {
    id: root

    property bool isSuccess: true
    property string message: ""

    readonly property color accentColor: isSuccess ? AppTheme.success : AppTheme.danger
    readonly property color accentSoftColor: isSuccess ? AppTheme.successSoft : AppTheme.dangerSoft

    width: 320
    height: 150
    modal: false
    focus: false
    closePolicy: Popup.CloseOnPressOutside
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? (parent.height - height) / 2 : 0
    opacity: 0

    background: Item {}

    onOpened: opacity = 1.0
    onClosed: opacity = 0.0

    Behavior on opacity {
        NumberAnimation { duration: 200; easing.type: Easing.InOutCubic }
    }

    Timer {
        id: autoCloseTimer
        interval: 2500
        onTriggered: root.close()
    }

    // Call instead of open() directly so the auto-close timer always restarts.
    function show(msg) {
        message = msg
        open()
        autoCloseTimer.restart()
    }

    Rectangle {
        anchors.fill: parent
        color: AppTheme.surface
        border.width: 1
        border.color: AppTheme.border
        radius: AppTheme.radiusCard

        Column {
            anchors.centerIn: parent
            width: parent.width - 48
            spacing: 14

            Rectangle {
                width: 44
                height: 44
                radius: width / 2
                color: root.accentSoftColor
                anchors.horizontalCenter: parent.horizontalCenter

                Canvas {
                    id: statusIcon
                    anchors.fill: parent
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        ctx.strokeStyle = root.accentColor
                        ctx.lineWidth = 3
                        ctx.lineCap = "round"
                        ctx.lineJoin = "round"
                        ctx.beginPath()
                        if (root.isSuccess) {
                            ctx.moveTo(width * 0.28, height * 0.52)
                            ctx.lineTo(width * 0.44, height * 0.68)
                            ctx.lineTo(width * 0.74, height * 0.32)
                        } else {
                            ctx.moveTo(width * 0.3, height * 0.3)
                            ctx.lineTo(width * 0.7, height * 0.7)
                            ctx.moveTo(width * 0.7, height * 0.3)
                            ctx.lineTo(width * 0.3, height * 0.7)
                        }
                        ctx.stroke()
                    }
                    Component.onCompleted: requestPaint()
                }
            }

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: AppTheme.textPrimary
                font.pixelSize: 15
                text: root.message
            }
        }
    }
}
