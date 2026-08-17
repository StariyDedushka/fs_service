import QtQuick

Row {
    id: root
    spacing: 12
    property alias labelText: label.text
    property alias labelWidth: label.width
    property alias borderColor: fieldRect.border.color
    property alias fieldMaxLength: editField.maximumLength
    property alias fieldValidator: editField.validator
    readonly property alias contents: editField.text
    property alias changeable: editField.readOnly
    signal edited()

    Text {
        id: label
        font.pixelSize: 16
        color: AppTheme.textSecondary
        anchors.verticalCenter: parent.verticalCenter
    }

    Rectangle {
        id: fieldRect
        width: editField.maximumLength * (editField.font.pixelSize / 1.5)
        height: 40
        radius: 8
        color: AppTheme.surface
        border.color: AppTheme.border
        border.width: 1
        opacity: parent.opacity

        TextInput {
            id: editField
            anchors.fill: parent
            padding: 10
            verticalAlignment: TextEdit.AlignVCenter
            font.pixelSize: 16
            color: AppTheme.textPrimary
            enabled: parent.enabled
            readOnly: !enabled
            maximumLength: 6
            onTextEdited: root.edited()
            HoverHandler {
                cursorShape: Qt.IBeamCursor
            }
        }
    }
}
