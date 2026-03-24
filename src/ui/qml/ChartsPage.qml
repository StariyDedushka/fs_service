import QtQuick
import QtQuick.Controls
import QtWebEngine
import QtWebChannel


Item {
    id: root

    CustomRangeSlider {
        id: timeRange
        width: chartArea.width
        height: 20
        anchors.top: parent.top
        anchors.horizontalCenter: chartArea.horizontalCenter
        anchors.margins: 10
        onRangeChanged: {
            updateDelay.restart()
        }
        Timer {
            id: updateDelay
            interval: 300
            repeat: false
            onTriggered: {
                appContext.dbManager.setDataStart(timeRange.fromValue)
                appContext.dbManager.setDataEnd(timeRange.toValue)
                console.log("time range from changed")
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
        anchors.top: timeRange.bottom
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

            signal dataUpdated(var data)
            signal controlRangesUpdated(var ranges)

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
        }
    }

    Rectangle {
        id: controlArea
        implicitWidth: 250
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 30
        color: "#d4edda"
        border.color: "#a1baa7"
        radius: 15


        Column {
            id: controlCol
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 20

            // CustomComboBox {
            //     id: dbCombobox
            //     dataModel: appContext.dbManager.getDbList()
            //     rectWidth: controlArea.width - 40
            //     onIsDownChanged: {
            //         isDown ? model = appContext.dbManager.getDbList() : 0
            //     }

            //     onActivated: {
            //         appContext.dbManager.connectToDb(currentText)
            //     }
            // }

            LabeledCheckbox {
                id: check1
                labelText: qsTr("checkbox 1")
                labelWidth: 50
            }
        }
    }
}
