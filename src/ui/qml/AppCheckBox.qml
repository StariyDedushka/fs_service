import QtQuick
import QtQuick.Controls

// Vector-drawn CheckBox — replaces the app's previous reliance on the platform's
// default Quick Controls style (whose checkmark glyph is a small bundled raster PNG)
// plus an item-level `scale: 1.5` transform, which together produced a visibly
// pixelated checkmark at Windows DPI scale factors above 100%. The box outline is a
// plain Rectangle (already resolution-independent); the checkmark itself is drawn on
// a Canvas — Qt Quick re-rasterizes Canvas content at the actual output resolution on
// every repaint, the same pattern SevenSegmentDisplay.qml already uses elsewhere in
// this app, so it stays crisp at any DPI without a static asset of any resolution.
CheckBox {
    id: control

    readonly property int indicatorSize: 20

    indicator: Rectangle {
        implicitWidth: control.indicatorSize
        implicitHeight: control.indicatorSize
        x: control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        radius: 4
        color: control.checked || control.checkState === Qt.PartiallyChecked
               ? (control.pressed ? AppTheme.accentDark : AppTheme.accent)
               : (control.pressed ? AppTheme.surfaceMuted : AppTheme.surface)
        border.width: control.checked ? 0 : (control.hovered ? 2 : 1)
        border.color: control.hovered ? AppTheme.accent : AppTheme.controlIdleBorder
        opacity: control.enabled ? 1.0 : 0.5

        Behavior on color { ColorAnimation { duration: AppTheme.animationFast } }
        Behavior on border.color { ColorAnimation { duration: AppTheme.animationFast } }

        // Focus ring — keyboard navigation (Tab/Space) must stay visible, just tidy.
        Rectangle {
            visible: control.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 2
            border.color: AppTheme.accentSoft
        }

        Canvas {
            id: checkCanvas
            anchors.fill: parent
            visible: control.checked
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.strokeStyle = "#ffffff"
                ctx.lineWidth = Math.max(1.5, width * 0.12)
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(width * 0.22, height * 0.52)
                ctx.lineTo(width * 0.42, height * 0.72)
                ctx.lineTo(width * 0.78, height * 0.28)
                ctx.stroke()
            }
            onVisibleChanged: if (visible) requestPaint()
            Component.onCompleted: requestPaint()
        }
    }

    contentItem: Label {
        text: control.text
        visible: text.length > 0
        font.pixelSize: AppTheme.fontBody
        color: control.enabled ? AppTheme.textPrimary : AppTheme.textSecondary
        leftPadding: control.indicator ? control.indicator.width + control.spacing : 0
        verticalAlignment: Text.AlignVCenter
    }
}
