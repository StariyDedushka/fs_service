import QtQuick
import QtQuick.Controls
import fs_service.Services

// Entry point for importing device logs from an SD card file. Deliberately
// independent of any connected device — the card can be read with no device present
// at all, so the model type is picked here explicitly instead of following
// DeviceStatus.modelDevice. Card presence (a mounted volume named FARMSIBSD) is polled
// reactively by SDManager, not just checked on click. See docs/claude/sd-card.md.
Item {
    id: root

    property bool reading: false
    property bool hasResult: false
    property bool hasError: false
    property string errorMessage: ""

    readonly property var supportedModels: ["102", "212"]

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

        // Model selector — required because SD reading no longer follows the
        // currently connected device (the card can be present with no device around).
        Column {
            id: modelSelectColumn
            anchors.top: cardStatusRow.bottom
            anchors.topMargin: AppTheme.spacingLarge
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: AppTheme.spacingXSmall

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Модель устройства")
                font.pixelSize: AppTheme.fontSecondary
                color: AppTheme.textSecondary
            }

            CustomComboBox {
                id: modelSelect
                anchors.horizontalCenter: parent.horizontalCenter
                width: 160
                height: 32
                dataModel: root.supportedModels
            }
        }

        // Persistent, centered read button — low-contrast until hovered, then accent.
        // Enabled purely by card presence, never by device connection state.
        Rectangle {
            id: readButton
            anchors.top: modelSelectColumn.bottom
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
                    SDManager.readFile(SDManager.cardFilePath, root.supportedModels[modelSelect.currentIndex])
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
