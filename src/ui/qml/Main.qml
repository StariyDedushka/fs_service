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
        TabBar {
            id: topBar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 55

            CustomTabButton {
                btnTextContent: qsTr("Главная")
                onClicked: loadPage(0)
            }

            CustomTabButton {
                btnTextContent: qsTr("Журналы и графики")
                onClicked: loadPage(1)
                enabled: mainPage.dataReceived
            }

            CustomTabButton {
                btnTextContent: qsTr("Отчеты")
                onClicked: loadPage(2)
                enabled: mainPage.dataReceived
            }

            CustomTabButton {
                btnTextContent: qsTr("Помощь")
                onClicked: loadPage(3)
            }

            CustomTabButton {
                btnTextContent: qsTr("Устройство")
                onClicked: loadPage(4)
                enabled: mainPage.dataReceived
            }
        }

        // StackView для переключения страниц
        StackLayout {
            id: stack
            anchors.top: topBar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom

            currentIndex: 0

         // Страница 1: Главная
            MainPage {
                id: mainPage
            }

        // Страница 2: Журналы и графики
            ChartsPage {
                id: chartsPage
            }

        // Страница 3: Отчеты
            ReportsPage {
                id: reportsPage
            }

        // Страница 4: Помощь
            HelpPage {
                id: helpPage
            }

        // Page 5: device parameters
            DevicePage {
                id: devicePage
            }

    }
}

    // Функция для переключения страниц
    function loadPage(pageIndex) {
        switch(pageIndex) {
            case 0:
                stack.currentIndex = 0
                break;
            case 1:
                stack.currentIndex = 1
                break;
            case 2:
                stack.currentIndex = 2
                break;
            case 3:
                stack.currentIndex = 3
                break;
            case 4:
                stack.currentIndex = 4
                break;
        }
    }
}
