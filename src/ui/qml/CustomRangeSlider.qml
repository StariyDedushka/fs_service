// RangeSlider.qml
import QtQuick
import QtQuick.Controls

Item {
    id: root

    property real fromValue: 0.0   // левая ручка [0..1]
    property real toValue: 1.0   // правая ручка [0..1]
    property real minRange: 0.01  // минимальная ширина диапазона

    onFromValueChanged: rangeChanged()
    onToValueChanged: rangeChanged()

    signal rangeChanged()

    height: 20

    // Трек
    Rectangle {
        id: track
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
        }
        height: 4
        radius: 2
        color: AppTheme.border

        // Выделенный диапазон
        Rectangle {
            x: leftHandle.x + leftHandle.width / 2
            width: rightHandle.x - leftHandle.x
            height: parent.height
            radius: parent.radius
            color: AppTheme.accent
        }
    }

    // Левая ручка
    Rectangle {
        id: leftHandle
        width: 18; height: 18
        radius: width / 2
        color: AppTheme.surface
        border.color: leftDrag.active ? AppTheme.accentDark : AppTheme.accent
        border.width: 2
        anchors.verticalCenter: track.verticalCenter

        // A plain `x: root.fromValue * (...)` binding gets permanently severed the
        // first time DragHandler writes to x directly. A Binding element re-applies
        // itself every time `when` becomes true again, so external resets of
        // fromValue (e.g. when new log data loads) keep moving the handle correctly
        // even after the user has dragged it before.
        Binding {
            target: leftHandle
            property: "x"
            value: root.fromValue * (root.width - leftHandle.width)
            when: !leftDrag.active
        }

        DragHandler {
            id: leftDrag
            xAxis {
                minimum: 0
                maximum: rightHandle.x - root.minRange * root.width - leftHandle.width
            }
            onActiveChanged: if (!active) root.rangeChanged()
        }

        onXChanged: {
            if (leftDrag.active)
                root.fromValue = x / (root.width - width)
        }
    }

    // Правая ручка
    Rectangle {
        id: rightHandle
        width: 18; height: 18
        radius: width / 2
        color: AppTheme.surface
        border.color: rightDrag.active ? AppTheme.accentDark : AppTheme.accent
        border.width: 2
        anchors.verticalCenter: track.verticalCenter

        Binding {
            target: rightHandle
            property: "x"
            value: root.toValue * (root.width - rightHandle.width)
            when: !rightDrag.active
        }

        DragHandler {
            id: rightDrag
            xAxis {
                minimum: leftHandle.x + root.minRange * root.width + rightHandle.width
                maximum: root.width - rightHandle.width
            }
            onActiveChanged: if (!active) root.rangeChanged()
        }

        onXChanged: {
            if (rightDrag.active)
                root.toValue = x / (root.width - width)
        }
    }
}
