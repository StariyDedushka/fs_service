import QtQuick

Item {
    id: root

    property string displayChar: "0"
    property color activeColor: "#020202"
    property color inactiveColor: "#eeeeee"
    property real size: 1.0

    width: 80 * size
    height: 140 * size

    property var segmentMap: ({
        '0': [1,1,1,1,1,1,0],
        '1': [0,1,1,0,0,0,0],
        '2': [1,1,0,1,1,0,1],
        '3': [1,1,1,1,0,0,1],
        '4': [0,1,1,0,0,1,1],
        '5': [1,0,1,1,0,1,1],
        '6': [1,0,1,1,1,1,1],
        '7': [1,1,1,0,0,0,0],
        '8': [1,1,1,1,1,1,1],
        '9': [1,1,1,1,0,1,1],
        'A': [1,1,1,0,1,1,1],
        'b': [0,0,1,1,1,1,1],
        'C': [1,0,0,1,1,1,0],
        'd': [0,1,1,1,1,0,1],
        'E': [1,0,0,1,1,1,1],
        'F': [1,0,0,0,1,1,1],
        ' ': [0,0,0,0,0,0,0]
    })

    Canvas {
        id: canvas
        anchors.fill: parent

        function drawNormalSegment(ctx, x, y, length, thickness, rotation, color) {
            ctx.save()
            ctx.translate(x, y)
            ctx.rotate(-rotation * Math.PI / 180)

            ctx.fillStyle = color
            ctx.beginPath()

            var outerHalfLen = length / 2
            var innerHalfLen = length * 0.3
            var outerHalfThick = thickness / 2
            var innerHalfThick = thickness * 0.3

            ctx.moveTo(-outerHalfLen, -outerHalfThick)
            ctx.lineTo( outerHalfLen, -outerHalfThick)
            ctx.lineTo( innerHalfLen,  innerHalfThick)
            ctx.lineTo(-innerHalfLen,  innerHalfThick)

            ctx.closePath()
            ctx.fill()
            ctx.restore()
        }

        function drawCenterSegment(ctx, x, y, length, thickness, color) {
            ctx.save()
            ctx.translate(x, y)

            ctx.fillStyle = color
            ctx.beginPath()

            var halfLen = length / 2
            var halfThick = thickness / 2
            var triangleWidth = thickness * 0.6

            ctx.moveTo(-halfLen, -halfThick)
            ctx.lineTo(-halfLen + triangleWidth, -halfThick)
            ctx.lineTo(-halfLen, 0)
            ctx.lineTo(-halfLen + triangleWidth, halfThick)
            ctx.lineTo(-halfLen, halfThick)
            ctx.lineTo(halfLen - triangleWidth, halfThick)
            ctx.lineTo(halfLen, 0)
            ctx.lineTo(halfLen - triangleWidth, -halfThick)
            ctx.lineTo(-halfLen + triangleWidth, -halfThick)

            ctx.closePath()
            ctx.fill()
            ctx.restore()
        }

        function updateDisplay() {
            var ctx = canvas.getContext("2d")
            var activeSegs = root.segmentMap[root.displayChar]
            if (!activeSegs) activeSegs = root.segmentMap[" "]

            ctx.clearRect(0, 0, width, height)

            var w = width
            var h = height

            var segThick = 0.2 * w
            var margin = 0.025 * w
            var horizLen = w * 0.8

            // Правильные пропорции:
            // Горизонтальные сегменты на 20% от краёв
            var topY = h * 0.1    // Верхний сегмент
            var bottomY = h * 0.9   // Нижний сегмент

            // Вертикальные сегменты занимают пространство между горизонтальными
            var vertLen = (bottomY - topY) / 2  // Делим пополам расстояние между горизонтальными

            // Центры вертикальных сегментов
            var upperVertY = topY + vertLen/2    // Центр верхнего вертикального
            var lowerVertY = bottomY - vertLen/2  // Центр нижнего вертикального

            var normalSegments = [
                // A - верхний горизонтальный
                { x: w/2, y: topY, len: horizLen, rot: 0 },

                // B - правый верхний вертикальный
                { x: w - margin - segThick/2, y: upperVertY, len: vertLen, rot: -90 },

                // C - правый нижний вертикальный
                { x: w - margin - segThick/2, y: lowerVertY, len: vertLen, rot: -90 },

                // D - нижний горизонтальный
                { x: w/2, y: bottomY, len: horizLen, rot: 180 },

                // E - левый нижний вертикальный
                { x: margin + segThick/2, y: lowerVertY, len: vertLen, rot: 90 },

                // F - левый верхний вертикальный
                { x: margin + segThick/2, y: upperVertY, len: vertLen, rot: 90 }
            ]

            for (var i = 0; i < 6; i++) {
                var seg = normalSegments[i]
                var color = activeSegs[i] === 1 ? root.activeColor : root.inactiveColor
                drawNormalSegment(ctx, seg.x, seg.y, seg.len, segThick, seg.rot, color)
            }

            // Центральный сегмент G
            var colorG = activeSegs[6] === 1 ? root.activeColor : root.inactiveColor
            drawCenterSegment(ctx, w/2, h/2, horizLen, segThick, colorG)
        }

        onPaint: updateDisplay()
    }

    onDisplayCharChanged: canvas.requestPaint()
    onActiveColorChanged: canvas.requestPaint()
    onInactiveColorChanged: canvas.requestPaint()
    onSizeChanged: canvas.requestPaint()
    Component.onCompleted: canvas.requestPaint()
}