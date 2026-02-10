import QtQuick
import QtQuick.Controls
import QtWebEngine

Item {
    id: root
    Rectangle {
        id: chartArea
        implicitWidth: parent.width / 2 + parent.width * 0.2
        implicitHeight: 600
        anchors.right: parent.right
        // anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 30
        color: "#d4edda"
        radius: 15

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



    Rectangle {
        implicitWidth:  parent.width - chartArea.implicitWidth
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 30
        color: "#d4edda"
        topLeftRadius: 15
        bottomLeftRadius: 15

        Column {
            id: checkboxesCol
            anchors.left: parent.left
            // anchors.bottom: parent.bottom
            anchors.top: parent.top
            spacing: 20


            LabeledCheckbox {
                id: check1
                labelText: qsTr("checkbox 1")
                labelWidth: 50
            }
    }
}
}
