import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Window {
    id: main
    width: 1200
    height: 680
    minimumWidth: 1000
    minimumHeight: 360
    visible: true
    title: qsTr("FS Service")

    Rectangle {
        anchors.fill: parent
        color: "#f0f0f0"

        // Верхняя панель с вкладками
        Rectangle {
            id: topBarContainer
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 45
            color: "white" // Фон панели

            // TabBar без фона
            TabBar {
                id: topBar
                anchors.fill: parent
                background: null // Убираем стандартный фон TabBar

                CustomTabButton {
                    id: btnMain
                    btnTextContent: qsTr("Главная")
                    onClicked: loadPage(0)
                }

                CustomTabButton {
                    id: btnCharts
                    btnTextContent: qsTr("Журналы и графики")
                    onClicked: loadPage(1)
                    enabled: mainPage.dataReceived
                }

                // CustomTabButton {
                //     id: btnReports
                //     btnTextContent: qsTr("Отчеты")
                //     onClicked: loadPage(2)
                //     enabled: mainPage.dataReceived
                // }

                CustomTabButton {
                    id: btnDevice
                    btnTextContent: qsTr("Устройство")
                    onClicked: loadPage(2)
                    enabled: mainPage.connected
                }

                CustomTabButton {
                    id: btnDaemon
                    btnTextContent: qsTr("Автозапуск")
                    onClicked: loadPage(3)
                }

                CustomTabButton {
                    id: btnHelp
                    btnTextContent: qsTr("Помощь")
                    onClicked: loadPage(4)
                }
            }

        }

        // StackView для переключения страниц
        StackLayout {
            id: stack
            anchors.top: topBarContainer.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            currentIndex: 0

            MainPage {
                id: mainPage
                // onDataReceivedChanged: dataReceived === true ?
                //                            stack.currentIndex = 1 :
                //                            stack.currentIndex = 0
            }
            ChartsPage { id: chartsPage }
            // ReportsPage { id: reportsPage }
            DevicePage { id: devicePage }
            DaemonPage { id: daemonPage }
            HelpPage { id: helpPage }
        }
    }

    // Функция для переключения страниц
    function loadPage(pageIndex) {
        stack.currentIndex = pageIndex

        // Анимируем слайдер к активной кнопке
        switch(pageIndex) {
            case 0:
                break
            case 1:
                break
            case 2:
                break
            case 3:
                break
            case 4:
                break
        }
    }
}