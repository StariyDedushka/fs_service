import QtQuick

// One entry in the Help tab's section list. Visual language matches
// CustomTabButton.qml (accent tint at ~12% when selected, ~7% on hover).
Item {
    id: root
    required property string label
    property bool selected: false
    signal activated()

    implicitHeight: 38

    // Background highlight is a separate layer so its opacity animation
    // doesn't fade the label text along with it.
    Rectangle {
        anchors.fill: parent
        radius: AppTheme.radiusControl
        color: AppTheme.accent
        opacity: root.selected ? 0.12 : (hoverHandler.hovered ? 0.07 : 0)

        Behavior on opacity {
            NumberAnimation { duration: AppTheme.animationFast }
        }
    }

    Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: AppTheme.spacingMedium
        anchors.rightMargin: AppTheme.spacingMedium
        text: root.label
        elide: Text.ElideRight
        font.pixelSize: AppTheme.fontBody
        font.weight: root.selected ? Font.DemiBold : Font.Normal
        color: root.selected ? AppTheme.accentDark : AppTheme.textPrimary
    }

    HoverHandler {
        id: hoverHandler
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: root.activated()
    }
}
