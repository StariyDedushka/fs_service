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
        color: "#FFFFFF"
        implicitWidth: root.rectWidth
        implicitHeight: root.rectHeight

        topLeftRadius: 15
        topRightRadius: 15
        bottomLeftRadius: root.popup.visible ? 0 : 15
        bottomRightRadius: root.popup.visible ? 0 : 15
    }

    contentItem: Text {
        leftPadding: 15
        rightPadding: root.indicator.width + root.spacing

        text: root.displayText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    delegate: ItemDelegate {
        width: root.width

        contentItem: Text {
            text: modelData
            verticalAlignment: Text.AlignVCenter
            leftPadding: 15
        }

        background: Rectangle {
            color: root.highlightedIndex === index ? "#F0F0F0" : "#FFFFFF"

            // Закругляем только последний элемент снизу
            radius: index === root.model.length - 1 ? 15 : 0

            // Применяем радиус только к нижним углам
            Rectangle {
                visible: index === root.model.length - 1
                anchors.fill: parent
                color: parent.color
                radius: 15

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
            color: "#FFFFFF"
            border.color: "#CCCCCC"
            radius: 15
        }
    }
}
