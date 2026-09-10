import QtQuick
import QtWebEngine
import QtWebChannel

// Hidden, dedicated chart rendering surface for PDF report generation — loads the
// same qrc:/charts/page.html / temp_chart.js the interactive ChartsPage.qml chart
// uses, so report chart generation never depends on ChartsPage's UI/live state (a
// second WebEngineView instance, not a second chart engine).
//
// Deliberately a plain Item living inside Main.qml's own Window, not a separate
// top-level Window — a second OS-level window positioned off-screen via x/y is at the
// mercy of the window manager, which is free to ignore that position and place it
// itself (several WMs do, showing it as an opaque rectangle on top of everything).
// An Item positioned off-screen in the parent Window's own local coordinate space has
// no such risk: anything outside that Window's actual pixel bounds is never
// composited to screen, full stop, regardless of WM behavior. Still `visible: true`
// (not `visible: false`) since QtWebEngine can skip renderer initialization for items
// that are never actually composited.
Item {
    id: root
    // Wide/short — matches the landscape report's stacked-chart layout (two charts,
    // one above the other, each spanning most of the page width but only a modest
    // height). A portrait-ish source aspect here would force the report to either
    // leave huge empty gutters beside a height-compressed image or overflow the page.
    width: 1600
    height: 340
    x: -3000
    y: -3000
    visible: true

    QtObject {
        id: bridgeWrapper
        WebChannel.id: "chartExportBridge"

        function deliverImage(variable, base64Png) {
            appContext.chartExportBridge.deliverImage(variable, base64Png)
        }

        signal renderRequested(string variable, var labels, var values, real rangeMin, real rangeMax, real controlLower, real controlUpper)

        Component.onCompleted: {
            appContext.chartExportBridge.renderRequested.connect(bridgeWrapper.renderRequested)
        }
    }

    WebChannel {
        id: channel
        registeredObjects: [bridgeWrapper]
    }

    WebEngineView {
        id: exportWebView
        anchors.fill: parent
        url: "qrc:/charts/page.html"
        settings.javascriptEnabled: true
        webChannel: channel

        onJavaScriptConsoleMessage: function(level, message, lineNumber, sourceID) {
            console.log("[chart export JS]", message, "at line", lineNumber, "in", sourceID)
        }
    }
}
