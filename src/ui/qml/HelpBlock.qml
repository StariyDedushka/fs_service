import QtQuick
import QtQuick.Layouts

// Renders one content block from HelpContent.qml's per-section `blocks` array.
// The only place in the Help tab that switches on block.type — adding a new
// type later (e.g. "code") means adding one branch here, nothing elsewhere.
Item {
    id: root
    required property var block

    implicitWidth: parent ? parent.width : 0
    implicitHeight: activeLoader.height
    width: implicitWidth
    height: implicitHeight

    Loader {
        id: activeLoader
        width: root.width
        sourceComponent: {
            switch (root.block.type) {
            case "heading": return headingComponent
            case "list": return listComponent
            case "numberedList": return numberedListComponent
            case "note": return noteComponent
            case "warning": return warningComponent
            case "image": return imageComponent
            case "link": return linkComponent
            case "text":
            default: return textComponent
            }
        }
    }

    Component {
        id: headingComponent
        Text {
            width: root.width
            text: root.block.content
            wrapMode: Text.WordWrap
            font.pixelSize: AppTheme.fontSectionTitle
            font.weight: Font.DemiBold
            color: AppTheme.textPrimary
        }
    }

    Component {
        id: textComponent
        Text {
            width: root.width
            text: root.block.content
            wrapMode: Text.WordWrap
            font.pixelSize: AppTheme.fontBody
            lineHeight: 1.4
            color: AppTheme.textPrimary
        }
    }

    Component {
        id: listComponent
        Column {
            width: root.width
            spacing: AppTheme.spacingXSmall
            Repeater {
                model: root.block.items
                delegate: RowLayout {
                    width: listComponent.width
                    spacing: AppTheme.spacingSmall
                    Text {
                        text: "•"
                        color: AppTheme.accent
                        font.pixelSize: AppTheme.fontBody
                    }
                    Text {
                        Layout.fillWidth: true
                        text: modelData
                        wrapMode: Text.WordWrap
                        font.pixelSize: AppTheme.fontBody
                        color: AppTheme.textPrimary
                    }
                }
            }
        }
    }

    Component {
        id: numberedListComponent
        Column {
            width: root.width
            spacing: AppTheme.spacingXSmall
            Repeater {
                model: root.block.items
                delegate: RowLayout {
                    width: numberedListComponent.width
                    spacing: AppTheme.spacingSmall
                    Text {
                        text: (index + 1) + "."
                        color: AppTheme.accent
                        font.pixelSize: AppTheme.fontBody
                    }
                    Text {
                        Layout.fillWidth: true
                        text: modelData
                        wrapMode: Text.WordWrap
                        font.pixelSize: AppTheme.fontBody
                        color: AppTheme.textPrimary
                    }
                }
            }
        }
    }

    Component {
        id: noteComponent
        Rectangle {
            width: root.width
            implicitHeight: noteText.implicitHeight + AppTheme.spacingMedium * 2
            radius: AppTheme.radiusControl
            color: AppTheme.accentSoft
            border.color: AppTheme.accent
            border.width: 1

            Text {
                id: noteText
                anchors.fill: parent
                anchors.margins: AppTheme.spacingMedium
                text: root.block.content
                wrapMode: Text.WordWrap
                font.pixelSize: AppTheme.fontBody
                color: AppTheme.textPrimary
            }
        }
    }

    Component {
        id: warningComponent
        Rectangle {
            width: root.width
            implicitHeight: warningText.implicitHeight + AppTheme.spacingMedium * 2
            radius: AppTheme.radiusControl
            color: AppTheme.dangerSoft
            border.color: AppTheme.danger
            border.width: 1

            Text {
                id: warningText
                anchors.fill: parent
                anchors.margins: AppTheme.spacingMedium
                text: root.block.content
                wrapMode: Text.WordWrap
                font.pixelSize: AppTheme.fontBody
                color: AppTheme.textPrimary
            }
        }
    }

    Component {
        id: linkComponent
        // { type: "link", content: <label text>, url: <target URL> } -- opens in
        // the system's default browser, same as any other external link from a
        // desktop app (never loaded in-app).
        Text {
            width: root.width
            text: "<a href=\"" + root.block.url + "\">" + root.block.content + "</a>"
            textFormat: Text.RichText
            wrapMode: Text.WordWrap
            font.pixelSize: AppTheme.fontBody
            color: AppTheme.textPrimary
            linkColor: AppTheme.accent
            onLinkActivated: (link) => Qt.openUrlExternally(link)

            HoverHandler {
                cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor
            }
        }
    }

    Component {
        id: imageComponent
        Column {
            width: root.width
            spacing: AppTheme.spacingXSmall

            Image {
                id: img
                width: parent.width
                height: sourceSize.height > 0 && sourceSize.width > 0
                        ? width * sourceSize.height / sourceSize.width
                        : 200
                fillMode: Image.PreserveAspectFit
                source: root.block.source
                asynchronous: true
            }

            Text {
                width: parent.width
                visible: !!root.block.caption
                text: root.block.caption || ""
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                font.pixelSize: AppTheme.fontCaption
                color: AppTheme.textSecondary
            }
        }
    }
}
