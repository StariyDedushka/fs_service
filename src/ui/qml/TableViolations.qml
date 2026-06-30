
import QtQuick
import QtQuick.Controls

TableView {
    id: root
    property bool isVisible: true
    opacity: isVisible ? 1 : 0
    height: 400
    width: 400
    enabled: isVisible
    visible: enabled

    Behavior on y {
        NumberAnimation {
            duration: 450
            easing.type: Easing.InOutQuad
        }
    }

    Behavior on opacity {
        NumberAnimation {
            duration: 400
            easing.type: Easing.InOutQuad
        }
    }

    model: tableViolations

    delegate: Rectangle {
        implicitWidth: root.width / tableViolations.columnCount
        implicitHeight: 40
        color: (row % 2) == 0 ? "#FFFFFF" : "#F5F5F5"
        border.width: 1
        border.color: "#DDDDDD"
        radius: 5

        // Основное отображение текста
        Text {
            anchors.fill: parent
            anchors.margins: 5
            text: display  // Используем роль "display"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        // EditDelegate для редактирования
        TableView.editDelegate: TextField {
            anchors.fill: parent
            text: display
            horizontalAlignment: TextInput.AlignHCenter
            verticalAlignment: TextInput.AlignVCenter

            Component.onCompleted: selectAll()

            TableView.onCommit: {
                // Правильное сохранение данных через модель
                let index = TableView.view.index(row, column)
                TableView.view.model.setData(index, text, Qt.EditRole)
            }
        }

        // Обработка клика для активации редактирования
        TapHandler {
            onTapped: {
                if (root.enabled && row > 0) { // Не редактируем заголовок
                    tableView.edit(row, column)
                }
            }
        }
    }
}