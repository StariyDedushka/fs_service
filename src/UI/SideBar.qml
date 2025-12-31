import QtQuick
import QtQuick.Controls


Rectangle {
    id: root
    color: "#BBBBBB"
    x: parent.width - (width + 30)
    y: parent.height - (height + 40)
    width: 70
    height: parent.height - 80
    radius: 15

    Image {
        id: imgburger
        source: "qrc:/resources/menu-burger.png"
        y: 15
        anchors.horizontalCenter: parent.horizontalCenter
        antialiasing: true
        width: 50
        height: 50
    }

    Button {
        width: 50
        height: 50

        background: Image {
            id: imgsave
            source: "qrc:/resources/disk.png"
            anchors.horizontalCenter: parent.horizontalCenter
            y: imgburger.y + height + 15
            width: parent.width
            height: parent.height
        }
    }

    Image {
        id: imgload
        source: "qrc:/resources/download.png"
        anchors.horizontalCenter: parent.horizontalCenter
        y: imgsave.y + height + 15
        width: 50
        height: 50
    }

    Image {
        id: imgjournal
        source: "qrc:/resources/journal.png"
        y: imgload.y + height + 15
        anchors.horizontalCenter: parent.horizontalCenter
        width: 50
        height: 50
    }

    Image {
        id: imgstats
        source: "qrc:/resources/stats.png"
        y: imgjournal.y + height + 15
        anchors.horizontalCenter: parent.horizontalCenter
        width: 50
        height: 50
    }

}
