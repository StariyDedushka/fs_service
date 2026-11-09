import QtQuick
import QtQuick.Controls
import fs_service.Services

// Entry point for importing device logs from an SD card file. Deliberately
// independent of any connected device — the card can be read with no device present
// at all. No model picker: the SD card file format is identical for 102/212 (same
// byte layout, no model-specific parsing -- confirmed via Protocol102::parseLogs()/
// Protocol212::parseLogs() being structurally identical), and the format carries no
// model-identifying marker to auto-detect from. The report/export template
// selection this used to also drive (ExportManager.setActiveTable/setActivePdf)
// always uses the "102" template now -- see docs/claude/sd-card.md. Card presence
// (a mounted volume named FARMSIBSD) is polled reactively by SDManager, not just
// checked on click.
Item {
    id: root

    property bool reading: false
    property bool hasResult: false
    property bool hasError: false
    property string errorMessage: ""

    // Fixed: SD reading no longer asks which model the card came from (see above).
    // ExportManager.setActiveTable/setActivePdf still need *some* id, and 102/212's
    // report templates do genuinely differ -- "102" was chosen as the fixed default.
    readonly property string sdReportModel: "102"

    function formatSize(bytes) {
        if (bytes >= 1024 * 1024)
            return (bytes / (1024 * 1024)).toFixed(2) + " " + qsTr("МБ")
        if (bytes >= 1024)
            return (bytes / 1024).toFixed(1) + " " + qsTr("КБ")
        return bytes + " " + qsTr("Б")
    }

    function formatDuration(ms) {
        if (ms >= 1000)
            return (ms / 1000).toFixed(2) + " " + qsTr("с")
        return ms + " " + qsTr("мс")
    }

    function formatPeriod(start, end) {
        return Qt.formatDateTime(start, "dd.MM.yyyy HH:mm") + " – " +
               Qt.formatDateTime(end, "dd.MM.yyyy HH:mm")
    }

    Connections {
        target: SDManager
        function onStarted() {
            root.reading = true
            root.hasError = false
        }
        function onFinished() {
            root.reading = false
        }
        function onLogDataReady(data) {
            root.hasResult = true
            root.hasError = false
        }
        function onError(message) {
            root.hasError = true
            root.hasResult = false
            root.errorMessage = message
        }
    }

    Rectangle {
        anchors.fill: parent
        color: AppTheme.surfaceMuted

        Text {
            id: pageTitle
            anchors.top: parent.top
            anchors.topMargin: AppTheme.spacingLarge
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Чтение с SD-карты")
            font.pixelSize: AppTheme.fontPageTitle
            font.weight: Font.DemiBold
            color: AppTheme.textPrimary
        }

        // Live card identification — reflects SDManager's reactive presence poll, not
        // a one-shot check. Confirms the detected volume's name matches FARMSIBSD.
        Row {
            id: cardStatusRow
            anchors.top: pageTitle.bottom
            anchors.topMargin: AppTheme.spacingSmall
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: AppTheme.spacingXSmall

            Rectangle {
                width: 8; height: 8
                radius: 4
                anchors.verticalCenter: parent.verticalCenter
                color: SDManager.cardPresent ? AppTheme.success : AppTheme.textSecondary
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: AppTheme.fontSecondary
                color: AppTheme.textSecondary
                text: {
                    if (!SDManager.cardPresent)
                        return qsTr("SD-карта не обнаружена")
                    if (!SDManager.cardFilePath)
                        return qsTr("Карта «%1» обнаружена, файл данных не найден").arg(SDManager.cardVolumeName)
                    return qsTr("Карта «%1» обнаружена").arg(SDManager.cardVolumeName)
                }
            }
        }

        // Safe-eject link — only meaningful (and shown) once a card is actually
        // detected. Text-link style, matching SetupWizardPage.qml's "Закрыть мастер".
        Text {
            id: ejectLink
            anchors.top: cardStatusRow.bottom
            anchors.topMargin: AppTheme.spacingXSmall
            anchors.horizontalCenter: parent.horizontalCenter
            visible: SDManager.cardPresent
            text: qsTr("Извлечь SD-карту")
            font.pixelSize: AppTheme.fontSecondary
            font.underline: ejectHover.hovered
            color: AppTheme.accent

            HoverHandler {
                id: ejectHover
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                onTapped: {
                    ejectFailedText.visible = !SDManager.ejectCard()
                }
            }
        }

        Text {
            id: ejectFailedText
            anchors.top: ejectLink.bottom
            anchors.topMargin: AppTheme.spacingXSmall
            anchors.horizontalCenter: parent.horizontalCenter
            visible: false
            text: qsTr("Не удалось извлечь карту — попробуйте снова или извлеките её вручную")
            font.pixelSize: AppTheme.fontCaption
            color: AppTheme.danger

            Connections {
                target: SDManager
                // Card presence changed (either a successful eject just removed it, or
                // a card was freshly (re)inserted) -- either way, a stale failure
                // message from a previous attempt no longer applies.
                function onCardPresenceChanged() { ejectFailedText.visible = false }
            }
        }

        // Persistent, centered read button — low-contrast until hovered, then accent.
        // Enabled purely by card presence, never by device connection state.
        Rectangle {
            id: readButton
            anchors.top: ejectFailedText.bottom
            anchors.topMargin: AppTheme.spacingLarge
            anchors.horizontalCenter: parent.horizontalCenter
            width: 240
            height: 72
            radius: AppTheme.radiusCard
            opacity: enabled ? 1.0 : 0.5
            enabled: !!SDManager.cardFilePath && !root.reading
            color: hoverHandler.hovered && enabled ? AppTheme.accent : AppTheme.surfaceAlt
            border.width: hoverHandler.hovered && enabled ? 0 : 1
            border.color: AppTheme.surfaceAltBorder

            Behavior on color { ColorAnimation { duration: AppTheme.animationNormal } }
            Behavior on border.width { NumberAnimation { duration: AppTheme.animationNormal } }

            Text {
                id: readButtonLabel
                anchors.centerIn: parent
                visible: !root.reading
                text: qsTr("Прочитать с SD-карты")
                font.pixelSize: AppTheme.fontBody
                font.weight: Font.DemiBold
                color: hoverHandler.hovered && readButton.enabled ? AppTheme.textOnAccent : AppTheme.textSecondary
                Behavior on color { ColorAnimation { duration: AppTheme.animationNormal } }
            }

            BusyIndicator {
                anchors.centerIn: parent
                visible: root.reading
                running: root.reading
            }

            HoverHandler {
                id: hoverHandler
                enabled: readButton.enabled
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                enabled: readButton.enabled
                onTapped: {
                    SDManager.readFile(SDManager.cardFilePath, root.sdReportModel)
                }
            }
        }

        Text {
            id: errorText
            anchors.top: readButton.bottom
            anchors.topMargin: AppTheme.spacingMedium
            anchors.horizontalCenter: parent.horizontalCenter
            width: 360
            visible: root.hasError
            text: root.errorMessage
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            color: AppTheme.danger
            font.pixelSize: AppTheme.fontSecondary
        }

        // Statistics panel — appears below the button after a successful read. The
        // button itself stays put (persistent) so re-reading doesn't move anything.
        Rectangle {
            id: statsPanel
            anchors.top: readButton.bottom
            anchors.topMargin: AppTheme.spacingLarge
            anchors.horizontalCenter: parent.horizontalCenter
            visible: root.hasResult && !root.hasError
            width: 420
            implicitHeight: statsColumn.implicitHeight + AppTheme.spacingLarge * 2
            radius: AppTheme.radiusCard
            color: AppTheme.surface
            border.width: 1
            border.color: AppTheme.border

            Column {
                id: statsColumn
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: AppTheme.spacingLarge
                width: parent.width - AppTheme.spacingLarge * 2
                spacing: AppTheme.spacingMedium

                Text {
                    text: qsTr("Результат чтения")
                    font.pixelSize: AppTheme.fontSectionTitle
                    font.weight: Font.DemiBold
                    color: AppTheme.textPrimary
                }

                Row {
                    width: parent.width
                    Text {
                        width: parent.width / 2
                        text: qsTr("Размер данных")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                    Text {
                        width: parent.width / 2
                        text: root.formatSize(SDManager.lastFileSize)
                        color: AppTheme.textPrimary
                        font.pixelSize: AppTheme.fontBody
                        horizontalAlignment: Text.AlignRight
                    }
                }

                Row {
                    width: parent.width
                    Text {
                        width: parent.width / 2
                        text: qsTr("Время чтения")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                    Text {
                        width: parent.width / 2
                        text: root.formatDuration(SDManager.lastReadDurationMs)
                        color: AppTheme.textPrimary
                        font.pixelSize: AppTheme.fontBody
                        horizontalAlignment: Text.AlignRight
                    }
                }

                Row {
                    width: parent.width
                    Text {
                        width: parent.width / 2
                        text: qsTr("Записей прочитано")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                    Text {
                        width: parent.width / 2
                        text: SDManager.lastEntryCount
                        color: AppTheme.textPrimary
                        font.pixelSize: AppTheme.fontBody
                        horizontalAlignment: Text.AlignRight
                    }
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: AppTheme.border
                }

                // Device(s) found on the card. The block headers carry model + six-digit
                // serial, so a card with several devices (102 and 212 together) can be
                // split instead of merged; the selection drives the report template,
                // its file name and the serial/verification date printed in it.
                Column {
                    width: parent.width
                    spacing: AppTheme.spacingXSmall
                    visible: SDManager.detectedDevices.length > 0

                    Text {
                        text: qsTr("Прибор на карте")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                    ComboBox {
                        width: parent.width
                        model: SDManager.detectedDevices
                        currentIndex: SDManager.selectedDeviceIndex
                        onActivated: (index) => SDManager.selectDevice(index)
                    }
                    Text {
                        visible: SDManager.selectedDeviceNextCalibrationDate !== ""
                        text: qsTr("Поверка до: %1").arg(SDManager.selectedDeviceNextCalibrationDate)
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                }

                // Only shown when the card actually holds more than one recording
                // session (see SDManager::onExtracted()'s session-boundary scan) —
                // a single-session card has nothing to pick between. Switching here
                // re-slices the already-read data (SDManager::selectSession()), no
                // re-read of the card.
                Column {
                    width: parent.width
                    spacing: AppTheme.spacingXSmall
                    visible: SDManager.detectedSessions.length > 1

                    Text {
                        text: qsTr("Период записи")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                    ComboBox {
                        id: sessionCombo
                        width: parent.width
                        model: SDManager.detectedSessions
                        currentIndex: SDManager.selectedSessionIndex
                        onActivated: (index) => SDManager.selectSession(index)
                    }
                }

                Column {
                    width: parent.width
                    spacing: AppTheme.spacingXSmall
                    Text {
                        text: qsTr("Охваченный период")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                    Text {
                        width: parent.width
                        text: root.formatPeriod(SDManager.lastPeriodStart, SDManager.lastPeriodEnd)
                        color: AppTheme.textPrimary
                        font.pixelSize: AppTheme.fontBody
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
