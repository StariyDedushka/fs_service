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
    property alias changeable: editable
    signal edited()

    Text {
        id: label
        text: qsTr("Placeholder")
        font.pixelSize: 16
        anchors.verticalCenter: parent.verticalCenter
    }

    Rectangle {
        id: fieldRect
        width: editField.maximumLength * (editField.font.pixelSize / 1.2)
        height: 40
        radius: 10
        color: "white"
        border.color: "#999999"
        border.width: 1
        opacity: parent.opacity

        TextInput {
            id: editField
            anchors.fill: parent
            padding: 10
            verticalAlignment: TextEdit.AlignVCenter
            font.pixelSize: 16
            enabled: parent.enabled
            readOnly: !enabled
            maximumLength: 6
            validator: RegularExpressionValidator {
                regularExpression: /^\d{1,6}$/
            }
            onTextEdited: root.edited()
        }
    }
}
