import QtQuick
import QtQuick.Controls
import fs_service.Storage 1.0

TableView {
    id: root
    property bool isVisible: true
    opacity: isVisible ? 1 : 0
    height: 400
    width: 400
    enabled: isVisible
    visible: enabled
    editTriggers: TableView.DoubleTapped | TableView.EditKeyPressed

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

    model: tableIntervals

    delegate: Rectangle {
        implicitWidth: root.width / tableIntervals.columnCount()
        implicitHeight: 25
        color:  {
            let normRow = tableIntervals.get(row, "norm")
            // console.log("QML norm row found: " + normRow)

            if(row % 2 != 0)
                return AppTheme.surface
            if(row < normRow)
                return AppTheme.tableRowBefore
            if(row > normRow)
                return AppTheme.tableRowAfter
            return AppTheme.tableRowAtNorm
        }

        border.width: 1
        border.color: AppTheme.border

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
                if (root.enabled && tableIntervals.row > 0 && tableIntervals.column > 0) { // Не редактируем заголовок и индексы
                    let modelIndex = tableIntervals.index(row, column)
                    tableIntervals.setData(modelIndex, text, Qt.EditRole)
                }
            }
        }
    }
}