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

    height: 12

    // Трек
    Rectangle {
        id: track
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
        }
        height: 12
        radius: 3
        color: "#ddd"

        // Выделенный диапазон
        Rectangle {
            x: leftHandle.x + leftHandle.width / 2
            width: rightHandle.x - leftHandle.x
            height: parent.height
            radius: parent.radius
            color: "#4a90d9"
        }
    }

    // Левая ручка
    Rectangle {
        id: leftHandle
        width: 12; height: track.height + 20
        radius: 5
        color: leftDrag.pressed ? "#2a70b9" : "#4a90d9"
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter
        x: root.fromValue * (root.width - width)

        DragHandler {
            id: leftDrag
            xAxis {
                minimum: 0
                maximum: rightHandle.x - root.minRange * root.width - leftHandle.width
            }
            onActiveChanged: if (!active) root.rangeChanged(root.fromValue, root.toValue)
        }

        onXChanged: {
            if (leftDrag.active)
                root.fromValue = x / (root.width - width)
        }
    }

    // Правая ручка
    Rectangle {
        id: rightHandle
        width: 12; height: track.height + 20
        radius: 5
        color: rightDrag.pressed ? "#2a70b9" : "#4a90d9"
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter
        x: root.toValue * (root.width - width)

        DragHandler {
            id: rightDrag
            xAxis {
                minimum: leftHandle.x + root.minRange * root.width + rightHandle.width
                maximum: root.width - rightHandle.width
            }
            onActiveChanged: if (!active) root.rangeChanged(root.fromValue, root.toValue)
        }

        onXChanged: {
            if (rightDrag.active)
                root.toValue = x / (root.width - width)
        }
    }
}
