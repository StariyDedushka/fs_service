import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import fs_service.ViewModels 1.0

Window {
    id: main
    width: 920
    height: 680
    minimumWidth: 480
    minimumHeight: 360
    visible: true
    title: qsTr("FS Service")



    Rectangle {
        anchors.fill: parent
        color: "#f0f0f0"

        // Верхняя панель с вкладками
        TabBar {
            id: topBar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 40

            CustomTabButton {
                btnTextContent: qsTr("Главная")
                onClicked: loadPage(0)
            }

            CustomTabButton {
                btnTextContent: qsTr("Журналы и графики")
                onClicked: loadPage(1)
            }

            CustomTabButton {
                btnTextContent: qsTr("Отчеты")
                onClicked: loadPage(2)
            }

            CustomTabButton {
                btnTextContent: qsTr("Помощь")
                onClicked: loadPage(3)
            }
        }

        // StackView для переключения страниц
        StackView {
            id: stackView
            anchors.top: topBar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom

            initialItem: mainPage

            // Страница 1: Главная
            Component {
                id: mainPage
                Item {
                    Rectangle {
                        anchors.fill: parent
                        color: "#bbbbbb"

                        // Сайдбар справа (только на главной странице)
                        SideBar {
                            id: sidebar
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                        }

                        // Основная область контента (слева от сайдбара)
                        Rectangle {
                            id: mainContent
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.right: sidebar.left
                            anchors.margins: 10
                            color: "#EEEEEE"
                            radius: 10

                            // Таблица 1
                            TableView {
                                id: tableLeft
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: saveLoadRow.top
                                anchors.margins: 10
                                width: 400

                                model: TableModelIntervals {
                                    id: tableLeftModel
                                }

                                delegate: Rectangle {
                                    implicitWidth: tableLeft.width / tableLeftModel.columnCount()
                                    implicitHeight: 40
                                    color: (row % 2) === 0 ? "#FFFFFF" : "#F5F5F5"
                                    border.width: 1
                                    border.color: "#DDDDDD"
                                    radius: 5
                                    Row {
                                        anchors.fill: parent
                                        anchors.margins: 5
                                        spacing: 10

                                        Text {
                                            width: parent.width * 0.2

                                            text: column === 0 ? interval :
                                                    column === 1 ? temperature :
                                                    column === 2 ? error :
                                                    column === 3 ? errorType : ""
                                            }
                                        }

                                    }
                                }

                            // Таблица 2
                            TableView {
                                id: tableRight
                                anchors.left: tableLeft.right
                                anchors.top: parent.top
                                anchors.bottom: saveLoadRow.top
                                anchors.margins: 10
                                width: 200

                                model: TableModelViolations {
                                    id: tableRightModel
                                }

                                delegate: Rectangle {
                                    implicitWidth: tableRight.width / tableRightModel.columnCount()
                                    implicitHeight: 40
                                    color: (row % 2) === 0 ? "#FFFFFF" : "#F5F5F5"
                                    border.width: 1
                                    border.color: "#DDDDDD"
                                    radius: 5
                                    Row {
                                        anchors.fill: parent
                                        anchors.margins: 5
                                        spacing: 10

                                        Text {
                                            width: parent.width * 1
                                            text: column === 0 ? counted :
                                                    column === 1 ? total : ""
                                        }

                                    }
                                }
                            }

                            // Кнопки загрузки/сохранения
                            Row {
                                id: saveLoadRow
                                anchors.bottom: parent.bottom
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottomMargin: 20
                                spacing: 20

                                Button {
                                    id: btnLoad
                                    text: "Загрузить"
                                    width: 100
                                    height: 40

                                    background: Rectangle {
                                        color: parent.down ? "#CCCCCC" : "#FFFFFF"
                                        border.color: "#CCCCCC"
                                        border.width: 1
                                        radius: 15
                                    }
                                }

                                Button {
                                    id: btnSave
                                    text: "Сохранить"
                                    width: 100
                                    height: 40

                                    background: Rectangle {
                                        color: parent.down ? "#CCCCCC" : "#FFFFFF"
                                        border.color: "#CCCCCC"
                                        border.width: 1
                                        radius: 15
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Страница 2: Журналы и графики
            Component {
                id: chartsPage
                Item {
                    Rectangle {
                        anchors.fill: parent
                        color: "#d4edda"

                        Text {
                            anchors.centerIn: parent
                            text: "Журналы и графики"
                            font.pixelSize: 24
                        }
                    }
                }
            }

            // Страница 3: Отчеты
            Component {
                id: reportsPage
                Item {
                    Rectangle {
                        anchors.fill: parent
                        color: "#d1ecf1"

                        Text {
                            anchors.centerIn: parent
                            text: "Отчеты"
                            font.pixelSize: 24
                        }
                    }
                }
            }

            // Страница 4: Помощь
            Component {
                id: helpPage
                Item {
                    Rectangle {
                        anchors.fill: parent
                        color: "#fff3cd"

                        Text {
                            anchors.centerIn: parent
                            text: "Помощь"
                            font.pixelSize: 24
                        }
                    }
                }
            }
        }
    }

    // Функция для переключения страниц
    function loadPage(pageIndex) {
        switch(pageIndex) {
            case 0:
                stackView.replace(mainPage);
                break;
            case 1:
                stackView.replace(chartsPage);
                break;
            case 2:
                stackView.replace(reportsPage);
                break;
            case 3:
                stackView.replace(helpPage);
                break;
        }
    }
}
