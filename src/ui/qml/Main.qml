import QtQuick
import QtQuick.Controls
// import QtQml.Models

Window {
    id: main
    width: 920
    height: 680
    minimumWidth: 480
    minimumHeight: 360
    visible: true
    title: qsTr("FS Service")

    TabBar {
        id: topBar
        CustomTabButton {
            btnTextContent: qsTr("Главная")
        }

        CustomTabButton {
            btnTextContent: qsTr("Журналы и графики")
        }

        CustomTabButton {
            btnTextContent: qsTr("Отчеты")
        }

        CustomTabButton {
            btnTextContent: qsTr("Помощь")
        }
    }

    StackView {
       id: mainView
       width: parent.width
       height: parent.height
       anchors.centerIn: parent

       // Главная страница с таблицами вывода устройства
       Item {
           id: tabMain
           Rectangle {
                id: mainBackground

                TableView {
                    id: tableLeft
                    model: ListModel {

                    }

                    delegate: Rectangle {
                        implicitHeight: 300
                        implicitWidth: 200
                        color: "#EEEEEE"
                        border.width: 1
                        border.color: "#DDDDDD"
                        radius: 15
                    }


                }

                SideBar {
                    id: sidebar

                }

                Item {
                 id: saveLoadRow
                 anchors.top: tableLeft
                 x: 200


                Button {
                      id: btnLoad
                      text: "Загрузить"
                      flat: true
                      x: parent.x
                      y: parent.height / 2

                      background: Rectangle {
                          implicitWidth: 20
                          implicitHeight: 10
                          border.color: parent.down ? "#FFCCCC" : "CCCCCC"
                          color: parent.down ? "#CCCCCC" : "transparent"
                          border.width: 1
                          radius: 15

                     }
                }

                Button {
                      id: btnSave
                      text: "Загрузить"
                      flat: true
                      x: parent.x
                      y: parent.height / 2

                      background: Rectangle {
                          implicitWidth: 20
                          implicitHeight: 10
                          border.color: parent.down ? "#FFCCCC" : "CCCCCC"
                          color: parent.down ? "#CCCCCC" : "transparent"
                          border.width: 1
                          radius: 15

                     }

              }
            }
       }
       }

       // Страница с графиками и журналами
       Item {
           id: tabCharts

       }

       // Страница с отчётами
       Item {
           id: tabReports
       }

       // Страница помощи
       Item {
           id: tabHelp
       }
    }

}
