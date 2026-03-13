import QtQuick
import QtQuick.Controls

Item {
    id: root

    property var checkpoints: []
    signal rangeChanged(real from, real to)

    property int currentIndex: 0

    readonly property real from: checkpoints.length > 0 ? checkpoints[currentIndex] : 0
    readonly property real to: checkpoints.length > 1 ? checkpoints[currentIndex + 1] : 0

    height: 22

    function xForIndex(idx) {
        if (checkpoints.length < 2) return 0
        return idx / (checkpoints.length - 1) * track.width
    }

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

        Rectangle {
            x: handle.x
            width: handle.width
            height: parent.height
            radius: parent.radius
            color: "#4a90d9"
            visible: root.checkpoints.length > 1
        }

        Repeater {
            model: root.checkpoints
            Rectangle {
                required property int index
                required property var modelData

                x: root.xForIndex(index) - width / 2
                anchors.verticalCenter: parent.verticalCenter
                width: 8; height: 8
                radius: 4
                color: index <= root.currentIndex + 1 ? "#2a70b9" : "#aaa"

                Text {
                    anchors {
                        horizontalCenter: parent.horizontalCenter
                        top: parent.bottom
                        topMargin: 4
                    }
                    text: modelData
                    font.pixelSize: 11
                    color: "#666"
                }
            }
        }
    }

    Rectangle {
        id: handle
        // Ширина от левой точки до правой
        width: root.xForIndex(root.currentIndex + 1) - root.xForIndex(root.currentIndex)
        height: track.height + 10
        radius: 5
        color: drag.active ? "#2a70b9" : "#4a90d9"
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter

        x: root.xForIndex(root.currentIndex)

        Behavior on x {
            enabled: !drag.active
            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
        }

        DragHandler {
            id: drag
            xAxis {
                minimum: 0
                maximum: root.xForIndex(root.checkpoints.length - 1)
            }
            onActiveChanged: {
                if (!active) {
                    var nearest = 0
                    var minDist = Infinity
                    for (var i = 0; i < root.checkpoints.length - 1; i++) {
                        var dist = Math.abs(handle.x - root.xForIndex(i))
                        if (dist < minDist) {
                            minDist = dist
                            nearest = i
                        }
                    }
                    root.currentIndex = nearest
                    root.rangeChanged(root.from, root.to)
                }
            }
        }
    }
}
