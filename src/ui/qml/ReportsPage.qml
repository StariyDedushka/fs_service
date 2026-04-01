import QtQuick
import QtQuick.Controls
import fs_service.Reports

Item {
    id: root
    BouncyButton {
        id: generateTableBtn
        text: qsTr("Сгенерировать таблицу")
        onClicked: {
            TableExportDispatcher.activeExporter().generateTable()
        }
    }
}
