import QtQuick
import QtQuick.Controls

ComboBox {
    id: root
    height: rectHeight
    width: rectWidth

    property var dataModel: []
    property int rectWidth: 200
    property int rectHeight: 40
    property bool isDown: down
    model: dataModel
    signal selectedItemChanged(var index)


    onCurrentTextChanged: {
        if (currentText !== "")
            selectedItemChanged(root.currentIndex)
    }
    background: Rectangle {
        id: comboRect
        color: AppTheme.surface
        border.color: AppTheme.border
        implicitWidth: root.rectWidth
        implicitHeight: root.rectHeight

        topLeftRadius: AppTheme.radiusControl
        topRightRadius: AppTheme.radiusControl
        bottomLeftRadius: root.popup.visible ? 0 : AppTheme.radiusControl
        bottomRightRadius: root.popup.visible ? 0 : AppTheme.radiusControl
    }

    // Vector-drawn dropdown arrow — every other visual part of this control (background,
    // text, popup) is already explicitly themed via AppTheme above, but the indicator was
    // still left to the QQuickStyle default, which pulls in a style-bundled arrow asset.
    // Drawing it here removes that last dependency, the same reasoning as AppCheckBox.qml.
    indicator: Canvas {
        id: dropArrow
        x: root.width - width - root.rightPadding / 2
        y: root.topPadding + (root.availableHeight - height) / 2
        width: 12
        height: 8
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = AppTheme.textSecondary
            ctx.beginPath()
            ctx.moveTo(0, height * 0.2)
            ctx.lineTo(width, height * 0.2)
            ctx.lineTo(width / 2, height)
            ctx.closePath()
            ctx.fill()
        }
        Component.onCompleted: requestPaint()
    }

    contentItem: Text {
        leftPadding: 15
        rightPadding: root.indicator.width + root.spacing

        text: root.displayText
        color: AppTheme.textPrimary
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    delegate: ItemDelegate {
        width: root.width

        contentItem: Text {
            text: modelData
            color: AppTheme.textPrimary
            verticalAlignment: Text.AlignVCenter
            leftPadding: 15
        }

        background: Rectangle {
            color: root.highlightedIndex === index ? AppTheme.accentSoft : AppTheme.surface

            // Закругляем только последний элемент снизу
            radius: index === root.model.length - 1 ? AppTheme.radiusControl : 0

            // Применяем радиус только к нижним углам
            Rectangle {
                visible: index === root.model.length - 1
                anchors.fill: parent
                color: parent.color
                radius: AppTheme.radiusControl

                // Маскируем верхние углы
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: parent.radius
                    color: parent.color
                }
            }
        }
    }

    popup: Popup {
        y: root.height
        width: root.width
        implicitHeight: contentItem.implicitHeight
        padding: 0

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            spacing: 0  // Убираем отступы между элементами
        }

        background: Rectangle {
            color: AppTheme.surface
            border.color: AppTheme.border
            radius: AppTheme.radiusControl
        }
    }
}
