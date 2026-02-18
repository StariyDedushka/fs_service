import QtQuick
import QtQuick.Controls
import QtWebEngine
import QtWebChannel

Item {
    id: root

    Rectangle {
        id: chartArea
        implicitWidth: parent.width - controlArea.width - 90
        implicitHeight: 600
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.top: parent.top
        anchors.margins: 30
        color: "#d4edda"
        radius: 15

        QtObject {
            id: dataBridgeWrapper
            WebChannel.id: "dataBridge"

            function getChartData() {
                return appContext.dataBridge.getChartData()
            }

            signal dataUpdated(var data)

            Component.onCompleted: {
                appContext.dataBridge.dataUpdated.connect(dataBridgeWrapper.dataUpdated)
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
        implicitWidth: 350
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 30
        color: "#d4edda"
        topLeftRadius: 15
        bottomLeftRadius: 15

        Column {
            id: controlCol
            anchors.left: parent.left
            anchors.top: parent.top
            spacing: 20

            ComboBox {
                id: selectDb
                model: appContext.dbManager.getDbList()
                onCurrentTextChanged: {
                    if (currentText !== "")
                        appContext.dbManager.connectToDb(currentText)
                }
            }

            LabeledCheckbox {
                id: check1
                labelText: qsTr("checkbox 1")
                labelWidth: 50
            }
        }
    }
}
