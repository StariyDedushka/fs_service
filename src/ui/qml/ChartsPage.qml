import QtCore
import QtQuick
import QtQuick.Controls
import QtWebEngine
import QtWebChannel
import fs_service.Storage
import fs_service.Reports
import fs_service.Services
import QtMultimedia

Item {
    id: root

    // Live [0,1] fraction → absolute date/time, computed from the full (un-cut) log
    // span. Used for the label above the slider so it updates on every drag frame,
    // without waiting for the debounced LogRepository.setLogDataRange() round-trip.
    function formatRangeTime(fraction) {
        var start = LogRepository.getLogsStartTime()
        var end = LogRepository.getLogsEndTime()
        var epoch = start + (end - start) * fraction
        return Qt.formatDateTime(new Date(epoch * 1000), "dd.MM.yyyy HH:mm")
    }

    Text {
        id: liveRangeLabel
        anchors.top: parent.top
        anchors.topMargin: 10
        anchors.horizontalCenter: chartArea.horizontalCenter
        font.pixelSize: 13
        color: AppTheme.textSecondary
        text: root.formatRangeTime(timeRange.fromValue) + "  –  " + root.formatRangeTime(timeRange.toValue)
    }

    CustomRangeSlider {
        id: timeRange
        width: chartArea.width
        anchors.top: liveRangeLabel.bottom
        anchors.topMargin: 8
        anchors.horizontalCenter: chartArea.horizontalCenter

        onRangeChanged: {
            rangeUpdateTimer.restart()
        }

        Connections {
            target: LogRepository
            function onLogsTimePeriodChanged() {
                timeRange.fromValue = 0
                timeRange.toValue = 1
            }
        }
    }

    // Debounce: the chart itself (temp_chart.js rebuild via DataBridge) only needs to
    // reflect the range once the user stops moving the slider — every movement restarts
    // this timer, so only the last movement in a burst actually triggers an update.
    Timer {
        id: rangeUpdateTimer
        interval: 300
        repeat: false
        onTriggered: {
            LogRepository.setLogDataRange(timeRange.fromValue, timeRange.toValue)
        }
    }

    Label {
        id: timePeriodDisplay
        anchors.top: timeRange.bottom
        anchors.topMargin: 10
        height: 30
        anchors.horizontalCenter: chartArea.horizontalCenter

        text: qsTr("Применено: %1 – %2").arg(LogRepository.logCutStartTime).arg(LogRepository.logCutEndTime)
        font.pixelSize: 13
        color: AppTheme.textSecondary
        verticalAlignment: Text.AlignVCenter
    }

    Rectangle {
        id: chartArea
        implicitWidth: parent.width - controlArea.width - 70
        implicitHeight: 600
        radius: 15
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.top: timePeriodDisplay.bottom
        anchors.topMargin: 10
        anchors.rightMargin: 30
        anchors.bottomMargin: 30
        border.color: AppTheme.border
        color: AppTheme.surface

        QtObject {
            id: dataBridgeWrapper
            WebChannel.id: "dataBridge"

            function getChartData() {
                return appContext.dataBridge.getChartData()
            }
            function getControlRanges() {
                return appContext.dataBridge.getControlRanges()
            }
            function saveChartImage(imageData) {
                console.log("saveChartImage proxy called")
                appContext.dataBridge.saveChartImage(imageData)
            }
            function getValueRanges() {
                return appContext.dataBridge.getValueRanges()
            }

            signal dataUpdated(var data)
            signal controlRangesUpdated(var ranges)
            signal saveChartRequested()

            Component.onCompleted: {
                appContext.dataBridge.dataUpdated.connect(dataBridgeWrapper.dataUpdated)
                appContext.dataBridge.controlRangesUpdated.connect(dataBridgeWrapper.controlRangesUpdated)
                appContext.dataBridge.saveChartRequested.connect(dataBridgeWrapper.saveChartRequested)
            }
        }

        WebChannel {
            id: channel
            registeredObjects: [dataBridgeWrapper]
        }

        WebEngineView {
            id: webView
            anchors.fill: parent
            anchors.margins: 15
            url: "qrc:/charts/page.html"
            settings.javascriptEnabled: true
            webChannel: channel

            onJavaScriptConsoleMessage: function(level, message, lineNumber, sourceID) {
                console.log("[JS]", message, "at line", lineNumber, "in", sourceID)
            }

            onLoadingChanged: function(loadRequest) {
                if (loadRequest.status === WebEngineView.LoadSucceededStatus) {
                    console.log("Chart page loaded")
                }
            }

            profile: WebEngineProfile {
                onDownloadRequested: function(download) {
                    const path = StandardPaths.writableLocation(StandardPaths.DownloadLocation).toString().replace("file://", "")
                    console.log("Path:", path)
                    download.downloadDirectory = path
                    download.downloadFileName = "chart.pdf"
                    download.accept()
                    console.log("State after accept:", download.state)
                }
            }
        }
    }

    Rectangle {
        id: controlArea
        implicitWidth: 250
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: 30
        anchors.topMargin: 30
        anchors.bottomMargin: 30
        color: AppTheme.surfaceAlt
        border.color: AppTheme.surfaceAltBorder
        radius: AppTheme.radiusCard

        Column {
            id: controlCol
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: AppTheme.spacingMedium
            spacing: AppTheme.spacingLarge

            Text {
                text: qsTr("Экспорт отчёта")
                font.pixelSize: AppTheme.fontSectionTitle
                font.weight: Font.DemiBold
                color: AppTheme.textPrimary
            }

            BouncyButton {
                id: openSettingsBtn
                text: qsTr("Сгенерировать")
                width: 200
                accentStyle: true
                onClicked: {
                    settingsPopup.open()
                }
            }

            Rectangle {
                width: 200; height: 1
                color: AppTheme.surfaceAltBorder
            }

            Column {
                spacing: AppTheme.spacingMedium

                Column {
                    spacing: AppTheme.spacingXSmall
                    Label {
                        text: qsTr("Местоположение")
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                    }
                    LabeledField {
                        id: locationField
                        onEdited: ReportMetadata.location = contents
                        fieldMaxLength: 20
                    }
                }

                Column {
                    spacing: AppTheme.spacingXSmall
                    Label {
                        text: qsTr("Организация")
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                    }
                    LabeledField {
                        id: companyField
                        onEdited: ReportMetadata.company = contents
                        fieldMaxLength: 20
                    }
                }

                Column {
                    spacing: AppTheme.spacingXSmall
                    Label {
                        text: qsTr("Ответственный")
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                    }
                    LabeledField {
                        id: responsibleField
                        onEdited: ReportMetadata.responsible = contents
                        fieldMaxLength: 20
                    }
                }
            }
        }
    }

    Popup {
        id: popup
        height: 150
        width: 350
        modal: true
        focus: true
        y: 0
        x: root.width / 2 - width / 2
        closePolicy: Popup.NoAutoClose
        property int lingerTime: 1500
        property bool isError: false
        opacity: 0

        onOpened: {
            timeout.start()
            opacity = 1.0
            y = parent.height / 2 - height / 2
        }

        Timer {
            id: relocateTimer
            interval: 300
            onTriggered: {
                popup.y = 0
                stop()
                popup.close()
            }
        }

        Timer {
            id: timeout
            onTriggered: {
                popup.y = root.height
                popup.opacity = 0
                stop()
                relocateTimer.start()
            }
            interval: 1500
        }

        Behavior on opacity {
            NumberAnimation {
                duration: 300
                easing: Easing.InOutCubic
            }
        }

        Behavior on y {
            SmoothedAnimation {
                velocity: 400
                easing: Easing.InOutCubic
            }
        }

        SoundEffect {
            id: successSound
            source: "qrc:/resources/sounds/success.wav"
            volume: 0.8
        }

        SoundEffect {
            id: errorSound
            source: "qrc:/resources/sounds/error.wav"
            volume: 0.8
        }

        Connections {
            target: ExporterProxy
            function onGenerated() {
                popup.isError = false
                popup.open()
                successSound.play()
            }
            function onGenerationError() {
                popup.isError = true
                popup.open()
                errorSound.play()
            }
        }

        Rectangle {
            id: contentsRect
            anchors.fill: parent
            color: AppTheme.surface
            radius: AppTheme.radiusCard
            border.width: 1
            border.color: AppTheme.border

            Column {
                anchors.centerIn: parent
                spacing: 10

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    font.pixelSize: 30
                    color: popup.isError ? AppTheme.danger : AppTheme.success
                    text: popup.isError ? "✕" : "✓"
                }

                Text {
                    id: popupText
                    anchors.horizontalCenter: parent.horizontalCenter
                    font.pixelSize: 16
                    color: AppTheme.textPrimary
                    text: popup.isError
                          ? qsTr("Не удалось сформировать отчёт")
                          : qsTr("Отчёт и таблица сформированы!")
                }
            }
        }
    }

    Popup {
        id: settingsPopup
        width: 380; height: 320
        anchors.centerIn: root
        modal: true
        focus: true
        Rectangle {
            id: settingsPopupRect
            anchors.fill: parent
            color: AppTheme.surface
            radius: AppTheme.radiusCard
            border.width: 1
            border.color: AppTheme.border

            Text {
                id: settingsTitle
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 20
                font.pixelSize: 18
                color: AppTheme.textPrimary
                text: qsTr("Настройки экспорта")
            }

            Column {
                id: col
                anchors.top: settingsTitle.bottom
                anchors.left: parent.left
                anchors.topMargin: 15
                anchors.leftMargin: 20
                spacing: 12
                LabeledCheckbox {
                    id: setInspectionsOn
                    labelText: qsTr("Включить инспекции в отчёт")
                }
                LabeledCheckbox {
                    id: setTableOn
                    labelText: qsTr("Включить таблицу в отчёт")
                }

                LabeledField {
                    id: intervalInput
                    property int interval: 1
                    labelText: qsTr("Интервал записей")
                    onEdited: {
                        interval = contents
                    }
                }
                LabeledCheckbox {
                    id: includeHeadersInput
                    property bool includeHeaders: checked ? true : false
                    labelText: qsTr("Заголовки на каждой странице")
                }
            }
        }
        BouncyButton {
            id: generateReportBtn
            text: qsTr("Сгенерировать")
            accentStyle: true
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: 15
            width: 150
            onClicked: {
                settingsPopup.close()
                ExportManager.setPdfSettings(setInspectionsOn.checked, setTableOn.checked, includeHeadersInput.checked)
                ExportManager.setTableSettings(intervalInput.interval, includeHeadersInput.checked)
                ExportManager.generateTable()
                ExportManager.generatePdf()
            }
        }
    }
}