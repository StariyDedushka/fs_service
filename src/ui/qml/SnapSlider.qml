import QtQuick
import QtQuick.Controls

Item {
    id: root

    property var checkpoints: []
    signal rangeChanged(real from, real to)

    property int currentIndex: 0
    property int rightIndex: checkpoints.length > 1 ? currentIndex + 1 : 0
    property bool threeHandleMode: false

    property real rangeMin: 0
    property real rangeMax: 0
    readonly property real from: checkpoints.length > 0 ? checkpoints[currentIndex] : 0
    readonly property real to: checkpoints.length > 1 ? checkpoints[rightIndex] : 0


    function updateCheckpoints() {
        if (rangeMax <= rangeMin) return

        // Например, 5 точек от rangeMin до rangeMax
        let newCheckpoints = []
        let step = (rangeMax - rangeMin) / 4
        for (let i = 0; i < 5; i++) {
            newCheckpoints.push(rangeMin + step * i)
        }
        checkpoints = newCheckpoints
    }

    function setBothHandles(leftValue, rightValue) {
        if (checkpoints.length === 0) return

        let leftIdx = findClosestIndex(leftValue)
        let rightIdx = findClosestIndex(rightValue)

        if (leftIdx > rightIdx) {
            let tmp = leftIdx
            leftIdx = rightIdx
            rightIdx = tmp
        }
        if (leftIdx === rightIdx) {
            rightIdx = Math.min(leftIdx + 1, checkpoints.length - 1)
        }

        currentIndex = leftIdx
        rightIndex = rightIdx
        updateRange()
    }


    function findClosestIndex(target) {
        if (checkpoints.length === 0) return -1

        let closestIdx = 0
        let smallestDiff = Math.abs(checkpoints[0] - target)

        for (let i = 1; i < checkpoints.length; i++) {
            let diff = Math.abs(checkpoints[i] - target)
            if (diff < smallestDiff) {
                smallestDiff = diff
                closestIdx = i
            }
        }
        return closestIdx
    }

    readonly property bool isFullRange: threeHandleMode && currentIndex === 0 && rightIndex === checkpoints.length - 1

    height: 22

    function xForIndex(idx) {
        if (checkpoints.length < 2) return 0
        return idx / (checkpoints.length - 1) * track.width
    }

    function updateRange() {
        rangeChanged(root.from, root.to)
    }

    // При изменении currentIndex в обычном режиме обновляем rightIndex
    // onCurrentIndexChanged: {
    //     if (!threeHandleMode && checkpoints.length > 1) {
    //         rightIndex = Math.min(currentIndex + 1, checkpoints.length - 1)
    //     }
    // }

    Rectangle {
        id: track
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
        }
        height: 12
        radius: 3
        color: AppTheme.border

        Rectangle {
            x: root.xForIndex(root.currentIndex)
            width: root.xForIndex(root.rightIndex) - root.xForIndex(root.currentIndex)
            height: parent.height
            radius: parent.radius
            color: AppTheme.accent
            visible: root.checkpoints.length > 1 && root.currentIndex < root.rightIndex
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
                color: {
                    if (root.threeHandleMode) {
                        return (index >= root.currentIndex && index <= root.rightIndex) ? AppTheme.accentDark : AppTheme.border
                    } else {
                        return (index === root.currentIndex || index === root.rightIndex) ? AppTheme.accentDark : AppTheme.border
                    }
                }

                Text {
                    anchors {
                        horizontalCenter: parent.horizontalCenter
                        top: parent.bottom
                        topMargin: 4
                    }
                    text: modelData
                    font.pixelSize: 14
                    color: AppTheme.textSecondary
                }
            }
        }
    }

    // Левая ручка (только в threeHandleMode)
    Rectangle {
        id: leftHandle
        visible: root.threeHandleMode && root.checkpoints.length > 1
        width: 14
        height: track.height + 10
        radius: 5
        color: leftMouseArea.pressed ? AppTheme.accentDark : AppTheme.accent
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter

        x: root.xForIndex(root.currentIndex) - width / 2

        Behavior on x {
            enabled: !leftMouseArea.pressed
            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
        }

        MouseArea {
            id: leftMouseArea
            anchors.fill: parent
            anchors.margins: -10
            drag.target: parent
            drag.axis: Drag.XAxis

            onPressed: {
                drag.minimumX = 0 - parent.width / 2
                drag.maximumX = root.xForIndex(root.rightIndex) - parent.width / 2 - 20
            }

            onReleased: {
                var handleCenter = parent.x + parent.width / 2
                var maxIdx = Math.max(0, root.rightIndex - 1)
                var nearestIdx = 0
                var minDist = Infinity
                for (var i = 0; i <= maxIdx; i++) {
                    var dist = Math.abs(handleCenter - root.xForIndex(i))
                    if (dist < minDist) {
                        minDist = dist
                        nearestIdx = i
                    }
                }
                root.currentIndex = nearestIdx
                updateRange()
            }
        }
    }

    // Правая ручка (только в threeHandleMode)
    Rectangle {
        id: rightHandle
        visible: root.threeHandleMode && root.checkpoints.length > 1
        width: 14
        height: track.height + 10
        radius: 5
        color: rightMouseArea.pressed ? AppTheme.accentDark : AppTheme.accent
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter

        x: root.xForIndex(root.rightIndex) - width / 2

        Behavior on x {
            enabled: !rightMouseArea.pressed
            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
        }

        MouseArea {
            id: rightMouseArea
            anchors.fill: parent
            anchors.margins: -10
            drag.target: parent
            drag.axis: Drag.XAxis

            onPressed: {
                drag.minimumX = root.xForIndex(root.currentIndex) - parent.width / 2 + 20
                drag.maximumX = root.xForIndex(root.checkpoints.length - 1) - parent.width / 2
            }

            onReleased: {
                var handleCenter = parent.x + parent.width / 2
                var minIdx = Math.min(root.checkpoints.length - 1, root.currentIndex + 1)
                var nearestIdx = minIdx
                var minDist = Infinity
                for (var i = minIdx; i <= root.checkpoints.length - 1; i++) {
                    var dist = Math.abs(handleCenter - root.xForIndex(i))
                    if (dist < minDist) {
                        minDist = dist
                        nearestIdx = i
                    }
                }
                root.rightIndex = nearestIdx
                updateRange()
            }
        }
    }

    // Центральная ручка (только в threeHandleMode)
    Rectangle {
        id: centerHandle
        visible: root.threeHandleMode && root.checkpoints.length > 1
        width: Math.min(
            Math.max(20, (root.xForIndex(root.rightIndex) - root.xForIndex(root.currentIndex)) * 0.6),
            track.width - 10
        )
        height: track.height + 10
        radius: 5
        color: {
            if (root.isFullRange) return AppTheme.mutedGray
            return centerMouseArea.pressed ? AppTheme.accentDark : AppTheme.accent
        }
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter
        opacity: root.isFullRange ? 0.5 : 1.0

        x: (root.xForIndex(root.currentIndex) + root.xForIndex(root.rightIndex)) / 2 - width / 2

        Behavior on x {
            enabled: !centerMouseArea.pressed
            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
        }

        MouseArea {
            id: centerMouseArea
            anchors.fill: parent
            anchors.margins: -10
            enabled: !root.isFullRange
            drag.target: parent
            drag.axis: Drag.XAxis

            property int startLeftIndex: 0
            property int startRightIndex: 0
            property real rangeWidth: 0

            onPressed: {
                startLeftIndex = root.currentIndex
                startRightIndex = root.rightIndex
                rangeWidth = root.xForIndex(startRightIndex) - root.xForIndex(startLeftIndex)
                drag.minimumX = 0 - parent.width / 2
                drag.maximumX = track.width - parent.width / 2
            }

            onMouseXChanged: {
                if (pressed && !root.isFullRange) {
                    if (parent.x < 0 - parent.width / 2) {
                        parent.x = 0 - parent.width / 2
                    }
                    if (parent.x + parent.width > track.width + parent.width / 2) {
                        parent.x = track.width - parent.width / 2
                    }
                }
            }

            onReleased: {
                if (!root.isFullRange) {
                    var centerX = parent.x + parent.width / 2
                    var rangeHalf = rangeWidth / 2

                    centerX = Math.max(rangeHalf, Math.min(track.width - rangeHalf, centerX))

                    var newLeftX = centerX - rangeHalf
                    var newRightX = centerX + rangeHalf

                    var nearestLeft = 0
                    var nearestRight = root.checkpoints.length - 1
                    var minLeftDist = Infinity
                    var minRightDist = Infinity

                    for (var i = 0; i < root.checkpoints.length; i++) {
                        var dist = Math.abs(newLeftX - root.xForIndex(i))
                        if (dist < minLeftDist) {
                            minLeftDist = dist
                            nearestLeft = i
                        }
                        dist = Math.abs(newRightX - root.xForIndex(i))
                        if (dist < minRightDist) {
                            minRightDist = dist
                            nearestRight = i
                        }
                    }

                    if (nearestLeft < nearestRight) {
                        root.currentIndex = nearestLeft
                        root.rightIndex = nearestRight
                    }

                    updateRange()
                }
            }
        }
    }

    // Оригинальная ручка для обычного режима (диапазон между соседними чекпоинтами)
    Rectangle {
        id: handle
        visible: !root.threeHandleMode
        width: root.xForIndex(root.rightIndex) - root.xForIndex(root.currentIndex)
        height: track.height + 10
        radius: 5
        color: origMouseArea.pressed ? AppTheme.accentDark : AppTheme.accent
        border { color: "white"; width: 2 }
        anchors.verticalCenter: track.verticalCenter

        x: root.xForIndex(root.currentIndex)

        Behavior on x {
            enabled: !origMouseArea.pressed
            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
        }

        MouseArea {
            id: origMouseArea
            anchors.fill: parent
            anchors.margins: -10
            drag.target: parent
            drag.axis: Drag.XAxis

            onPressed: {
                drag.minimumX = 0
                drag.maximumX = root.xForIndex(root.checkpoints.length - 2)
            }

            onReleased: {
                var nearest = 0
                var minDist = Infinity
                // Ищем только среди допустимых начальных позиций (не включая последний чекпоинт)
                for (var i = 0; i < root.checkpoints.length - 1; i++) {
                    var dist = Math.abs(parent.x - root.xForIndex(i))
                    if (dist < minDist) {
                        minDist = dist
                        nearest = i
                    }
                }
                root.currentIndex = nearest
                // rightIndex's own declarative binding (rightIndex: currentIndex + 1,
                // see its property declaration above) only holds until the first time
                // anything assigns to it directly -- setBothHandles() does exactly
                // that (needed for three-handle mode, where left/right move
                // independently), which permanently breaks the binding for every mode,
                // single-handle included. From that point on, dragging this handle
                // only ever updated currentIndex, leaving rightIndex stuck at whatever
                // it was last explicitly set to -- once currentIndex drifted past that
                // stale value, width (xForIndex(rightIndex) - xForIndex(currentIndex))
                // went negative and the highlighted bar/handle both disappeared
                // (the checkpoint dots stayed visible, which is exactly the "collapses
                // into two points" symptom). Single-handle mode's own invariant is
                // simply rightIndex === currentIndex + 1, so re-assert it explicitly
                // here rather than relying on a binding that's already gone by the
                // time any device's slider gets seeded via setBothHandles().
                root.rightIndex = Math.min(nearest + 1, root.checkpoints.length - 1)
                updateRange()
            }
        }
    }
}