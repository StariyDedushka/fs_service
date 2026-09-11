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
        // Explicit rather than left at the style's implicit default: the popup's
        // own height cap below (maxVisibleItems * itemHeight) needs to know each
        // row's real height ahead of time to compute a reliable scroll threshold.
        height: 40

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
        id: comboPopup
        y: root.height
        width: root.width
        // Capped rather than always exactly contentItem.implicitHeight -- a long
        // list (e.g. the si3k control-range combo's 10 entries) used to just make
        // the popup grow indefinitely instead of scrolling. Fewer items than this
        // still render at their natural height with no scrollbar (Math.min just
        // picks contentHeight in that case) -- existing shorter combos elsewhere
        // are unaffected.
        readonly property int itemHeight: 40
        readonly property int maxVisibleItems: 5
        implicitHeight: Math.min(contentItem.contentHeight, maxVisibleItems * itemHeight)
        padding: 0

        contentItem: ListView {
            id: popupListView
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            spacing: 0  // Убираем отступы между элементами
            boundsBehavior: Flickable.StopAtBounds

            // Thin, blue, obviously-draggable scroll indicator -- only appears
            // once the list is actually taller than the popup's capped height
            // (ScrollBar.AsNeeded). Mouse-wheel scrolling works for free (ListView
            // is a Flickable); dragging this handle is ScrollBar's own built-in
            // behavior, untouched here -- only its look (background/contentItem)
            // is restyled, not its interaction.
            ScrollBar.vertical: ScrollBar {
                id: popupScrollBar
                policy: ScrollBar.AsNeeded
                width: 5
                contentItem: Rectangle {
                    implicitWidth: popupScrollBar.width
                    radius: width / 2
                    color: AppTheme.accent
                    opacity: popupScrollBar.pressed ? 1.0 : 0.7
                    Behavior on opacity { NumberAnimation { duration: 100 } }
                }
                background: Item {}
            }
        }

        background: Rectangle {
            color: AppTheme.surface
            border.color: AppTheme.border
            radius: AppTheme.radiusControl
        }
    }
}
