import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    color: "#aaaaaa"
    width: expanded ? 250 : 50
    height: parent.height

    anchors.right: parent.right
    anchors.top: parent.top
    anchors.bottom: parent.bottom

    radius: 15

    property bool expanded: true

    Behavior on width {
        NumberAnimation { duration: 200; easing.type: Easing.InOutQuad }
    }

    Column {
        id: buttonColumn
        anchors.top: parent.top
        anchors.topMargin: 20
        anchors.right: parent.right
        anchors.rightMargin: 25
        spacing: 15

        // burger
        StackedIconButton {
            id: btnBurger
            source: "qrc:/resources/menu-burger.png"
            onClicked: {
                root.expanded = !root.expanded
                console.log("btn burger clicked!")
                console.log("expanded?", root.expanded)
            }
        }

        // save
        StackedIconButton {
            id: btnSave
            source: "qrc:/resources/save.png"
            topNeighbor: btnBurger
        }

        // load
        StackedIconButton {
            id: btnLoad
            source: "qrc:/resources/load.png"
            topNeighbor: btnSave
        }

        // journal
        StackedIconButton {
            id: btnJournal
            source: "qrc:/resources/journal.png"
            topNeighbor: btnLoad
        }

        // stats
        StackedIconButton {
            id: btnStats
            source: "qrc:/resources/stats.png"
            topNeighbor: btnJournal
        }
    }

}
