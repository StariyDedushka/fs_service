import QtQuick
import QtQuick.Controls

TabButton {
    id: root
    width: (font.pixelSize * 0.85) * btnTextContent.length  +  20
    height: 36
    required property string btnTextContent

    contentItem: Text {
        text: root.btnTextContent
        font.pixelSize: 16
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        Canvas {
            id: tabCanvas
            anchors.fill: parent
            onPaint: {
                var ctx  =  getContext("2d")
                ctx.reset()

                // Очищаем canvas
                ctx.clearRect(0, 0, width, height)

                // Настройки линии
                ctx.strokeStyle  =  "#555555"
                ctx.lineWidth  =  2
                ctx.lineCap  =  "round"

                // Первая линия
                ctx.beginPath()
                ctx.moveTo(0, 5)
                ctx.lineTo(0, height - 5)
                ctx.stroke()

                // Вторая линия
                ctx.beginPath()
                ctx.moveTo(width, 5)
                ctx.lineTo(width, height - 5)
                ctx.stroke()
            }

                onWidthChanged: tabCanvas.requestPaint()
                onHeightChanged: tabCanvas.requestPaint()

        }

        color: down ? "#AAAAAA" : "#DDDDDD"
    }

}
