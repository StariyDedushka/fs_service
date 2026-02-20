import QtQuick
import QtQuick.Controls

ComboBox {
    id: selectDb
    height: rectHeight
    width: rectWidth

    property var dataModel: []
    property int rectWidth: 200
    property int rectHeight: 40
    property bool isDown: down
    model: dataModel


    onCurrentTextChanged: {
        if (currentText !== "")
            appContext.dbManager.connectToDb(currentText)
    }
    background: Rectangle {
        id: comboRect
        color: "#FFFFFF"
        implicitWidth: selectDb.rectWidth
        implicitHeight: selectDb.rectHeight

        topLeftRadius: 15
        topRightRadius: 15
        bottomLeftRadius: selectDb.popup.visible ? 0 : 15
        bottomRightRadius: selectDb.popup.visible ? 0 : 15
    }

    contentItem: Text {
        leftPadding: 15
        rightPadding: selectDb.indicator.width + selectDb.spacing

        text: selectDb.displayText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    delegate: ItemDelegate {
        width: selectDb.width

        contentItem: Text {
            text: modelData
            verticalAlignment: Text.AlignVCenter
            leftPadding: 15
        }

        background: Rectangle {
            color: selectDb.highlightedIndex === index ? "#F0F0F0" : "#FFFFFF"

            // Закругляем только последний элемент снизу
            radius: index === selectDb.model.length - 1 ? 15 : 0

            // Применяем радиус только к нижним углам
            Rectangle {
                visible: index === selectDb.model.length - 1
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
        y: selectDb.height
        width: selectDb.width
        implicitHeight: contentItem.implicitHeight
        padding: 0

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: selectDb.popup.visible ? selectDb.delegateModel : null
            currentIndex: selectDb.highlightedIndex
            spacing: 0  // Убираем отступы между элементами
        }

        background: Rectangle {
            color: "#FFFFFF"
            border.color: "#CCCCCC"
            radius: 15
        }
    }
}
