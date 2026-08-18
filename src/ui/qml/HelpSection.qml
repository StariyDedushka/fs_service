import QtQuick

// Renders one section from HelpContent.qml: a title followed by its blocks,
// stacked vertically. Purely presentational — knows nothing about which
// section is "current" or how navigation works (that's HelpPage.qml's job).
Column {
    id: root
    required property var section

    spacing: AppTheme.spacingLarge

    Text {
        width: root.width
        text: root.section.title
        wrapMode: Text.WordWrap
        font.pixelSize: AppTheme.fontPageTitle
        font.weight: Font.DemiBold
        color: AppTheme.textPrimary
    }

    Repeater {
        model: root.section.blocks
        // See HelpPage.qml's nav Repeater for why this is an inline wrapper
        // instead of using HelpBlock directly as the delegate type.
        delegate: Item {
            id: blockDelegate
            required property var modelData
            width: root.width
            height: blockItem.implicitHeight

            HelpBlock {
                id: blockItem
                width: blockDelegate.width
                block: blockDelegate.modelData
            }
        }
    }
}
