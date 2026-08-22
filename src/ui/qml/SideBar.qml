import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    color: AppTheme.sidebarBackground
    width: expanded ? expandedWidth : minimizedWidth
    height: parent.height

    anchors.right: parent.right
    anchors.top: parent.top
    anchors.bottom: parent.bottom

    topLeftRadius: 15
    bottomLeftRadius: 15

    property bool expanded: false
    property int expandedWidth: 350
    property int minimizedWidth: 75

    Behavior on width {
        NumberAnimation { duration: 200; easing.type: Easing.InOutQuad }
    }

    Column {
        id: buttonColumn
        anchors.top: parent.top
        anchors.topMargin: 20
        anchors.right: parent.right
        anchors.rightMargin: 10
        spacing: 15

        // burger
        StackedIconButton {
            id: btnBurger
            source: "qrc:/resources/menu-burger.png"
            onClicked: {
                root.expanded = !root.expanded
            }
        }

        // save
        StackedIconButton {
            id: btnSave
            source: "qrc:/resources/save.png"
            // topNeighbor: btnBurger
        }

        // load
        StackedIconButton {
            id: btnLoad
            source: "qrc:/resources/load.png"
            // topNeighbor: btnSave
        }

        // journal
        StackedIconButton {
            id: btnJournal
            source: "qrc:/resources/journal.png"
            // topNeighbor: btnLoad
        }

        // stats
        StackedIconButton {
            id: btnStats
            source: "qrc:/resources/stats.png"
            // topNeighbor: btnJournal
        }
    }

}
