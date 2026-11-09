import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtWebEngine
import QtWebChannel
import fs_service.Storage
import fs_service.Reports
import fs_service.Services
import QtMultimedia

Item {
    id: root

    // Set by Main.qml to true exactly when this tab is the StackLayout's current
    // item. Drives chartSurfaceReady below — see that property's comment for why
    // this exists (Windows Chart.js rendering bug).
    property bool isActiveTab: false

    // Latches true the first time this tab becomes active, and never resets.
    // StackLayout gives every non-current child visible: false — since ChartsPage
    // isn't the initial tab (MainPage is), its WebEngineView would otherwise be
    // *constructed* while hidden. A QQuickWebEngineView's Chromium compositor
    // surface initialized while hidden can fail to ever properly attach on some
    // Qt/RHI/platform combinations (confirmed root cause of the chart not
    // appearing on Windows 11, while the always-visible ChartExportView.qml's
    // identical chart machinery works fine — see docs/claude/chartjs-windows.md).
    // Deferring construction via the Loader below until the tab has been shown at
    // least once avoids the "constructed hidden" state entirely; once attached,
    // StackLayout toggling visible on/off again is fine.
    property bool chartSurfaceReady: false
    onIsActiveTabChanged: if (isActiveTab) chartSurfaceReady = true
    Component.onCompleted: if (isActiveTab) chartSurfaceReady = true

    // Bumped whenever LogRepository.logsTimePeriodChanged fires — read (but
    // otherwise unused) inside formatRangeTime() purely to give its binding a
    // tracked dependency on "new logs arrived". getLogsStartTime()/getLogsEndTime()
    // below are Q_INVOKABLE method calls, not property reads, so QML's binding
    // engine can't see them change on its own; without this, the label stays stuck
    // showing 1970-epoch time (computed before any logs existed) until the user
    // first drags the slider, since fromValue/toValue getting reset to 0/1 on load
    // is a no-op when they're already 0/1 and so never fires a change signal either.
    property int logsRevision: 0

    function formatRangeTime(fraction) {
        var _dep = root.logsRevision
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
                root.logsRevision++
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

    // Per-variable visibility toggles for the interactive chart above — independent
    // of the PDF report's fixed two-chart output, purely for on-screen exploration.
    Row {
        id: variableToggleRow
        anchors.top: timePeriodDisplay.bottom
        anchors.topMargin: 6
        anchors.horizontalCenter: chartArea.horizontalCenter
        spacing: AppTheme.spacingMedium

        function pushVisibility() {
            // Guarded: assigning each checkbox's initial `checked:` literal below
            // fires checkedChanged during that checkbox's own construction — before
            // later siblings in this Row exist yet (still null), and before the
            // chart surface (deferred behind chartLoader — see chartSurfaceReady's
            // comment) has necessarily been loaded at all.
            var bridge = (chartLoader && chartLoader.item) ? chartLoader.item.dataBridgeWrapper : null
            if (!bridge) return;
            bridge.visibleVariablesChanged({
                temperatureIn: toggleTempIn ? toggleTempIn.checked : true,
                temperatureOut: toggleTempOut ? toggleTempOut.checked : false,
                humidityIn: toggleHumidIn ? toggleHumidIn.checked : true,
                humidityOut: toggleHumidOut ? toggleHumidOut.checked : false
            })
        }

        LabeledCheckbox {
            id: toggleTempIn
            labelText: qsTr("Т (внутр.)")
            fontSize: AppTheme.fontCaption
            checked: true
            onActive: variableToggleRow.pushVisibility()
        }
        LabeledCheckbox {
            id: toggleTempOut
            labelText: qsTr("Т (внешн.)")
            fontSize: AppTheme.fontCaption
            checked: false
            onActive: variableToggleRow.pushVisibility()
        }
        LabeledCheckbox {
            id: toggleHumidIn
            labelText: qsTr("Вл (внутр.)")
            fontSize: AppTheme.fontCaption
            checked: true
            onActive: variableToggleRow.pushVisibility()
        }
        LabeledCheckbox {
            id: toggleHumidOut
            labelText: qsTr("Вл (внешн.)")
            fontSize: AppTheme.fontCaption
            checked: false
            onActive: variableToggleRow.pushVisibility()
        }
    }

    Rectangle {
        id: chartArea
        implicitWidth: parent.width - controlArea.width - 70
        implicitHeight: 600
        radius: 15
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.top: variableToggleRow.bottom
        anchors.topMargin: 10
        anchors.rightMargin: 30
        anchors.bottomMargin: 30
        border.color: AppTheme.border
        color: AppTheme.surface

        // Deferred: see chartSurfaceReady's comment on root. Constructing the
        // WebEngineView only once this tab has actually been shown avoids the
        // hidden-at-construction state that broke chart rendering on Windows 11.
        Loader {
            id: chartLoader
            anchors.fill: parent
            anchors.margins: 15
            active: root.chartSurfaceReady
            sourceComponent: chartSurfaceComponent
        }
    }

    Component {
        id: chartSurfaceComponent

        Item {
            id: chartSurface
            // Exposed so code outside this Component (pushVisibility() above) can
            // still reach the bridge via chartLoader.item.dataBridgeWrapper — ids
            // declared inside a Component are scoped to it, not visible in the
            // enclosing file's flat id namespace.
            property alias dataBridgeWrapper: dataBridgeWrapper

            QtObject {
                id: dataBridgeWrapper
                WebChannel.id: "dataBridge"

                function getChartData() {
                    return appContext.dataBridge.getChartData()
                }
                function getControlRanges() {
                    return appContext.dataBridge.getControlRanges()
                }
                function getValueRanges() {
                    return appContext.dataBridge.getValueRanges()
                }

                signal dataUpdated(var data)
                signal controlRangesUpdated(var ranges)
                // Purely QML-side — driven directly by the checkboxes above, not by
                // any C++ signal, so no Component.onCompleted relay is needed for
                // this one.
                signal visibleVariablesChanged(var variables)

                Component.onCompleted: {
                    appContext.dataBridge.dataUpdated.connect(dataBridgeWrapper.dataUpdated)
                    appContext.dataBridge.controlRangesUpdated.connect(dataBridgeWrapper.controlRangesUpdated)
                }
            }

            WebChannel {
                id: channel
                registeredObjects: [dataBridgeWrapper]
            }

            WebEngineView {
                id: webView
                anchors.fill: parent
                url: "qrc:/charts/page.html"
                settings.javascriptEnabled: true
                webChannel: channel
                // No custom profile: falls through to the shared default profile —
                // matching ChartExportView.qml's exportWebView exactly, instead of
                // the off-the-record anonymous profile this used to declare (whose
                // onDownloadRequested handler was dead code from an earlier,
                // since-superseded "print via browser download" approach — actual
                // PDF export goes through ChartExportBridge/PdfExporter now).

                onJavaScriptConsoleMessage: function(level, message, lineNumber, sourceID) {
                    console.log("[JS]", message, "at line", lineNumber, "in", sourceID)
                }

                onLoadingChanged: function(loadRequest) {
                    if (loadRequest.status === WebEngineView.LoadSucceededStatus) {
                        console.log("Chart page loaded")
                    }
                }
            }
        }
    }

    Rectangle {
        id: controlArea
        implicitWidth: 300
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

                Column {
                    spacing: AppTheme.spacingXSmall
                    Label {
                        text: qsTr("Следующая поверка")
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                    }
                    LabeledField {
                        id: calibrationDateField
                        onEdited: ReportMetadata.nextCalibrationDate = contents
                        fieldMaxLength: 20
                    }
                    // When a live device is connected, its factory verification date is
                    // authoritative and goes into the report (date + 2 years, same rule
                    // as the reference tool) -- the field above then only applies to
                    // SD-card sessions, where the date cannot be read from the card.
                    Label {
                        visible: DeviceStatus.nextVerificationDate !== ""
                        text: qsTr("из прибора: %1").arg(DeviceStatus.nextVerificationDate)
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                    }
                }

                Column {
                    spacing: AppTheme.spacingXSmall
                    enabled: DeviceStatus.modelDevice !== "si3k"
                    visible: enabled
                    Label {
                        text: qsTr("Датчик")
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                    }
                    TabBar {
                        id: sensorSourceBar
                        height: 60
                        currentIndex: ReportMetadata.isExternalSensor ? 1 : 0
                        onCurrentIndexChanged: ReportMetadata.isExternalSensor = (currentIndex === 1)

                        CustomTabButton {
                            btnTextContent: qsTr("Внутренний")
                            height: 36
                        }
                        CustomTabButton {
                            btnTextContent: qsTr("Внешний")
                            height: 36
                        }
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

        // Explicitly transparent rather than left at the style default -- see
        // MainPage.qml's loadingPopup for why (unstyled Popup background differs
        // between Windows and Linux, showing as a black border on Windows).
        background: Item {}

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

        // Explicitly transparent rather than left at the style default -- see
        // MainPage.qml's loadingPopup for why (unstyled Popup background differs
        // between Windows and Linux, showing as a black border on Windows).
        background: Item {}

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
                    enabled: SerialDispatcher.activeProtocol === "si3k" ? true : false
                    visible: enabled
                }
                LabeledCheckbox {
                    id: setTableOn
                    labelText: qsTr("Включить таблицу в отчёт")
                    enabled: SerialDispatcher.activeProtocol === "si3k" ? true : false
                    visible: enabled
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
                    enabled: setTableOn.enabled
                    visible: enabled
                    labelText: qsTr("Заголовки на каждой странице")
                }

                // Report output folder -- asked once on first launch, changeable here
                // (complaint R0: reports used to disappear into a folder next to the
                // installed program on C:).
                Row {
                    spacing: 8
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Папка отчётов: %1").arg(Settings.reportDirectory !== ""
                                                           ? Settings.reportDirectory
                                                           : qsTr("не выбрана"))
                        font.pixelSize: AppTheme.fontSecondary
                        color: AppTheme.textSecondary
                        width: 360
                        elide: Text.ElideMiddle
                    }
                    BouncyButton {
                        width: 120
                        height: 34
                        text: qsTr("Изменить")
                        onClicked: reportFolderDialog.open()
                    }
                }
            }
        }
        BouncyButton {
            id: generateReportBtn
            text: qsTr("Сгенерировать")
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

    // Changing the report folder later (the first-run prompt lives in Main.qml).
    FolderDialog {
        id: reportFolderDialog
        title: qsTr("Выберите папку для сохранения отчётов")
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)

        onAccepted: {
            var path = selectedFolder.toString().replace(/^file:\/\//, "")
            if (/^\/[A-Za-z]:/.test(path))
                path = path.substring(1)
            Settings.reportDirectory = decodeURIComponent(path)
        }
    }
}