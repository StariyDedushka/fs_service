import QtQuick
import QtQuick.Controls
import QtWebEngine

Item {
    id: root
    Rectangle {
        anchors.fill: parent
        color: "#d4edda"

        Text {
            anchors.centerIn: parent
            text: "Журналы и графики"
            font.pixelSize: 24
        }

        WebEngineView {
            id: chartView
            anchors.fill: parent

            url: "qrc:/charts/page.html"
        }

    }
}
