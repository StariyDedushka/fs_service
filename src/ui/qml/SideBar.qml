import QtQuick
import QtQuick.Controls


Rectangle {
    id: root
    color: "#BBBBBB"

    x: parent.width - (width + 30)
    y: parent.height + (height + 40)

    width: expanded ? 250 : btnBurger.width + 20
    height: parent.height - 80

    bottomLeftRadius: 15
    topLeftRadius: 15

    property bool expanded: true


    // burger
    StackedIconButton {
        id: btnBurger
        anchors.horizontalCenter: parent.horizontalCenter
        onClicked {
            root.expanded: root.expanded ? false : true
        }

        background: Image {
            source: "qrc:/resources/menu-burger.png"
        }
    }

    // save
    StackedIconButton {
        id: btnSave
        anchors.horizontalCenter: parent.horizontalCenter

        background: Image {
            source: "qrc:/resources/save.png"
        }
    }

    // load
    StackedIconButton {
        id: btnLoad
        anchors.horizontalCenter: parent.horizontalCenter

        background: Image {
            source: "qrc:/resources/load.png"
        }
    }

    // journal
    StackedIconButton {
        id: btnJournal
        anchors.horizontalCenter: parent.horizontalCenter

        background: Image {
            source: "qrc:/resources/journal.png"
        }
    }

    // stats
    StackedIconButton {
        id: btnStats
        anchors.horizontalCenter: parent.horizontalCenter

        background: Image {
            source: "qrc:/resources/stats.png"
        }
    }

    Item {
        id: intervalsControls
        anchors.right: parent.left
        width: 150
        height: 100
        y: parent.height + height
        visible: root.expanded

        Rectangle {
            id: period
            width: 120
            height: 25
            anchors.top: parent
            anchors.left: parent.left + 60
            radius: 15
            color: "#FFFFFF"

            TextInput {
                width: parent.width
                displayText: qsTr("Период, минуты")
                onTextEdited: textEdited()
                anchors.centerIn: parent
                visible: parent.visible
            }
        }

        Rectangle {
            id: delay
            width: 120
            height: 25
            anchors.top: period.bottom
            anchors.left: parent.left + 60
            radius: 15
            color: "#FFFFFF"
            visible: root.expanded

            TextInput {
                width: parent.width
                displayText: qsTr("Задержка, минуты")
                onTextEdited: textEdited()
                anchors.centerIn: parent
                visible: parent.visible
            }
        }
    }

}
