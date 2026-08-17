import QtQuick

// Custom-drawn progress bar (rounded track + animated fill) used instead of the
// default QtQuick.Controls ProgressBar, to match this app's hand-styled control look
// and to give a smooth, "live" feel when the value jumps between discrete steps.
Item {
    id: root
    property real value: 0 // 0..1
    property color trackColor: AppTheme.border
    property color fillColor: AppTheme.accent
    implicitHeight: 10

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.trackColor
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        radius: height / 2
        color: root.fillColor
        width: Math.max(height, root.width * Math.min(Math.max(root.value, 0), 1))

        Behavior on width {
            NumberAnimation { duration: 280; easing.type: Easing.OutCubic }
        }
    }
}
