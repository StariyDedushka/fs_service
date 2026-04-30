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

    // Добавляем свойства для хранения текущего диапазона в числовом виде
    property real currentFromValue: 0
    property real currentToValue: 1

    CustomRangeSlider {
        id: timeRange
        width: chartArea.width
        height: 20
        anchors.top: parent.top
        anchors.horizontalCenter: chartArea.horizontalCenter
        anchors.margins: 10

        // Используем числовые значения для слайдера
        fromValue: currentFromValue
        toValue: currentToValue

        onRangeChanged: {
            updateDelay.restart()
        }

        // Добавляем обработчик для инициализации значений после загрузки данных
        Component.onCompleted: {
            // Инициализируем значения слайдера
            currentFromValue = 0
            currentToValue = 1
        }

        Connections {
            target: DeviceInfo
            function onLogsTimePeriodChanged() {
                // Сбрасываем слайдер при изменении периода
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
                // Сохраняем текущие значения
                currentFromValue = timeRange.fromValue
                currentToValue = timeRange.toValue

                // Обновляем диапазон в C++
                DeviceInfo.setLogDataRange(timeRange.fromValue, timeRange.toValue)
                console.log("time range from-to changed:", timeRange.fromValue, timeRange.toValue)
            }
        }
    }

    Label {
        id: timePeriodDisplay
        anchors.top: timeRange.bottom
        height: 40
        anchors.horizontalCenter: chartArea.horizontalCenter

        property string displayText: ""

        Timer {
            id: displayUpdateTimer
            interval: 100
            repeat: false
            onTriggered: {
                var fromStr = DeviceInfo.getLogCutStartTimeString()
                var toStr = DeviceInfo.getLogCutEndTimeString()
                timePeriodDisplay.displayText = fromStr + " - " + toStr
            }
        }

        text: displayText

        Component.onCompleted: {
            // Обновляем отображение при загрузке
            displayUpdateTimer.start()
        }

        Connections {
            target: DeviceInfo
            function onLogsDataChanged() {
                displayUpdateTimer.start()
            }
        }
    }

    Rectangle {
        id: chartArea
        implicitWidth: parent.width - controlArea.width - 70
        implicitHeight: 600
        radius: 15
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.top: timePeriodDisplay.bottom
        anchors.margins: 30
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
        anchors.margins: 30
        color: "#ABCeE6"
        border.color: "#a1baa7"
        radius: 15

        Column {
            id: controlCol
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 20

            LabeledCheckbox {
                id: check1
                labelText: qsTr("checkbox 1")
                labelWidth: 50
            }
        BouncyButton {
            id: generateTableBtn
            text: qsTr("Сгенерировать таблицу")
            width: 200
            onClicked: {
                TableExportDispatcher.exporter.generateTable()
                PdfExportDispatcher.exporter.createPdf()
                popup.open()
                }
        }


        Column {
            Label {
                text: qsTr("Местоположение")
                font.pixelSize: 16
            }
            LabeledField {
                id: locationField
                onEdited: DeviceInfo.setLocation(contents)
                fieldMaxLength: 20
            }
        }
        Column {
            Label {
                text: qsTr("Организация")
                font.pixelSize: 16
            }
            LabeledField {
            id: companyField
            onEdited: DeviceInfo.setCompany(contents)
                fieldMaxLength: 20
            }
        }
        Column {
            Label {
                text: qsTr("Ответственный")
                font.pixelSize: 16
            }
            LabeledField {
                id: responsibleField
                onEdited: DeviceInfo.setResponsible(contents)
                fieldMaxLength: 20
            }
        }

        LabeledField {
        }
        LabeledField {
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
            Text {
            id: popupText
            anchors.fill: parent
            font.pointSize: 16
            text: qsTr("Отчёт и таблица сформированы!")
            }
        }
        }
    }
}