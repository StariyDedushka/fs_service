import QtQuick
import QtQuick.Controls

// Help tab shell. Layout/navigation/scrolling are complete and stable; the
// only thing that changes when real help text is ready is HelpContent.qml's
// `sections` array — see docs/claude/help-ui.md.
Item {
    id: root

    HelpContent {
        id: helpContent
    }

    property int currentIndex: 0
    readonly property var currentSection:
        helpContent.sections.length > 0 ? helpContent.sections[currentIndex] : null

    Rectangle {
        anchors.fill: parent
        color: AppTheme.surfaceMuted

        Column {
            id: page
            anchors.fill: parent
            anchors.margins: AppTheme.spacingLarge
            spacing: AppTheme.spacingMedium

            // --- Header ---
            Text {
                text: qsTr("Помощь")
                font.pixelSize: AppTheme.fontPageTitle
                font.weight: Font.DemiBold
                color: AppTheme.textPrimary
            }

            // --- Navigation + content ---
            Row {
                width: page.width
                height: page.height - y
                spacing: AppTheme.spacingMedium

                // Navigation
                Rectangle {
                    id: navPanel
                    width: 220
                    height: parent.height
                    radius: AppTheme.radiusCard
                    color: AppTheme.surfaceAlt
                    border.color: AppTheme.surfaceAltBorder
                    border.width: 1

                    Column {
                        anchors.fill: parent
                        anchors.margins: AppTheme.spacingSmall
                        spacing: AppTheme.spacingXSmall

                        Repeater {
                            model: helpContent.sections
                            // Wrapped in an inline anonymous delegate rather than using
                            // HelpNavItem directly as the delegate type: Repeater's
                            // implicit modelData/index context properties don't reach
                            // AOT-compiled named delegate types reliably in this Qt
                            // version, so they're captured here as required properties
                            // and passed down explicitly instead.
                            delegate: Item {
                                id: navDelegate
                                required property var modelData
                                required property int index
                                width: navPanel.width - AppTheme.spacingSmall * 2
                                height: navItem.implicitHeight

                                HelpNavItem {
                                    id: navItem
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    label: navDelegate.modelData.title
                                    selected: navDelegate.index === root.currentIndex
                                    onActivated: root.currentIndex = navDelegate.index
                                }
                            }
                        }
                    }
                }

                // Content
                Rectangle {
                    id: contentPanel
                    width: parent.width - navPanel.width - parent.spacing
                    height: parent.height
                    radius: AppTheme.radiusCard
                    color: AppTheme.surface
                    border.color: AppTheme.border
                    border.width: 1
                    clip: true

                    Flickable {
                        id: contentFlick
                        anchors.fill: parent
                        anchors.margins: AppTheme.spacingLarge
                        contentWidth: width
                        contentHeight: sectionLoader.item ? sectionLoader.item.implicitHeight : 0
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        Loader {
                            id: sectionLoader
                            width: contentFlick.width
                            active: root.currentSection !== null
                            sourceComponent: HelpSection {
                                width: contentFlick.width
                                section: root.currentSection
                            }
                        }

                        // Shown only while there is genuinely no content to
                        // display (e.g. HelpContent.qml's sections array is
                        // ever emptied) — not a stand-in for missing text,
                        // which HelpContent.qml's own placeholders cover.
                        Text {
                            anchors.centerIn: parent
                            visible: root.currentSection === null
                            text: qsTr("Выберите раздел")
                            font.pixelSize: AppTheme.fontBody
                            color: AppTheme.textSecondary
                        }
                    }
                }
            }
        }
    }
}
