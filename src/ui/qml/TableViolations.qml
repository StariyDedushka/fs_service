
import QtQuick
import QtQuick.Controls

TableView {
    id: root
    property bool isVisible: true
    opacity: isVisible ? 1 : 0
    height: 400
    width: 150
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

    model: tableViolations

    delegate: Rectangle {
        implicitWidth: root.width / tableViolations.columnCount()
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

    }
}