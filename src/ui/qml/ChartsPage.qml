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

    property real currentFromValue: 0
    property real currentToValue: 1

    CustomRangeSlider {
        id: timeRange
        width: chartArea.width
        height: 20
        anchors.top: parent.top
        anchors.horizontalCenter: chartArea.horizontalCenter
        anchors.margins: 10

        fromValue: currentFromValue
        toValue: currentToValue

        onRangeChanged: {
            updateDelay.restart()
        }

        Component.onCompleted: {
            currentFromValue = 0
            currentToValue = 1
        }

        Connections {
            target: DeviceInfo
            function onLogsTimePeriodChanged() {
                currentFromValue = 0
                currentToValue = 1
                timeRange.fromValue = 0
                timeRange.toValue = 1
            }
        }

        Timer {
            id: updateDelay
            interval: 200
            repeat: false
            onTriggered: {
                currentFromValue = timeRange.fromValue
                currentToValue = timeRange.toValue
                DeviceInfo.setLogDataRange(timeRange.fromValue, timeRange.toValue)
                console.log("time range from-to changed:", timeRange.fromValue, timeRange.toValue)
            }
        }
    }

    Label {
        id: timePeriodDisplay
        anchors.top: timeRange.bottom
        anchors.topMargin: 10
        height: 40
        anchors.horizontalCenter: chartArea.horizontalCenter

        text: DeviceInfo.logCutStartTime + " - " + DeviceInfo.logCutEndTime
        font.pixelSize: 14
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
        border.color: "#AAAAAA"
        color: "#FFFFFF"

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
        color: "#ABCeE6"
        border.color: "#a1baa7"
        radius: 15
        enabled: DeviceInfo.device === "si3k" ? true : false
        visible: enabled


        Column {
            id: controlCol
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 20

            BouncyButton {
                id: openSettingsBtn
                text: qsTr("Сгенерировать")
                width: 200
                onClicked: {
                    settingsPopup.open()
                }
            }

            Column {
                spacing: 5
                Label {
                    text: qsTr("Местоположение")
                    font.pixelSize: 16
                }
                LabeledField {
                    id: locationField
                    onEdited: DeviceInfo.location = contents
                    fieldMaxLength: 20
                }
            }

            Column {
                spacing: 5
                Label {
                    text: qsTr("Организация")
                    font.pixelSize: 16
                }
                LabeledField {
                    id: companyField
                    onEdited: DeviceInfo.company = contents
                    fieldMaxLength: 20
                }
            }

            Column {
                spacing: 5
                Label {
                    text: qsTr("Ответственный")
                    font.pixelSize: 16
                }
                LabeledField {
                    id: responsibleField
                    onEdited: DeviceInfo.responsible = contents
                    fieldMaxLength: 20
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
                popup.open()
                successSound.play()
            }
            function onGenerationError() {
                popup.open()
                errorSound.play()
            }
        }

        Rectangle {
            id: contentsRect
            anchors.fill: parent
            color: "#DDDDDD"
            radius: 10

            Text {
                id: popupText
                anchors.centerIn: parent
                font.pointSize: 16
                text: qsTr("Отчёт и таблица сформированы!")
            }
        }
    }


Popup {
    id: settingsPopup
    width: 350; height: 250
    anchors.centerIn: root
    Rectangle {
        id: settingsPopupRect
        anchors.fill: parent
    Column {
        id: col
        anchors.left: parent.left
        anchors.top: parent.top
        width: 200; height: 40 * 4
        anchors.margins: 10
        LabeledCheckbox {
            id: setInspectionsOn
            labelText: qsTr("Включить инспекции в отчёт")
            property bool activated: checked
            onActive: {
                if(active)
                PdfExportDispatcher.exporter.setInspectionsIncluded(true)
                else
                PdfExportDispatcher.exporter.setInspetionsIncluded(false)
            }
        }
        LabeledCheckbox {
            id: setTableOn
            labelText: qsTr("Включить таблицу в отчёт")
            onActive: {
                if(active)
                PdfExportDispatcher.exporter.setTableIncluded(true)
                else
                PdfExportDispatcher.exporter.setTableIncluded(false)
            }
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
    anchors.bottom: parent.bottom
    anchors.right: parent.right
    anchors.margins: 10
    width: 150
    onClicked: {
        popup.open()
        settingsPopup.close()
        TableExportDispatcher.exporter.setTableSettings(
                    intervalInput.interval,
                    includeHeadersInput.includeHeaders)
        TableExportDispatcher.exporter.generateTable()
        PdfExportDispatcher.exporter.createPdf()
        }

    }
    }
}