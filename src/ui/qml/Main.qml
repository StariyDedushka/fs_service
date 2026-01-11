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

            initialItem: devicePage

            // Страница 1: Главная

            Component {
                id: devicePage
                DevicePage {
                }
            }


            // Страница 2: Журналы и графики
            Component {
                id: chartsPage
                ChartsPage {
                }
            }


            // Страница 3: Отчеты
            Component {
                id: reportsPage
                ReportsPage {
                }
            }


            // Страница 4: Помощь
            Component {
                id: helpPage
                HelpPage {
                }
            }

    }
}

    // Функция для переключения страниц
    function loadPage(pageIndex) {
        switch(pageIndex) {
            case 0:
                stackView.replace(devicePage);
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
