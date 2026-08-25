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
    title: qsTr("FS Service") + " " + appContext.appVersion
    // Window/taskbar icon is set application-wide in main.cpp
    // (QApplication::setWindowIcon()) -- QtQuick's Window/ApplicationWindow types
    // have no scriptable `icon` QML property in this Qt version (confirmed: both
    // reject it at runtime with "Cannot assign to non-existent property"), unlike
    // QtWidgets' QMainWindow. See docs/claude/app-icon.md.

    // Hidden PDF chart rendering surface — see ChartExportView.qml's doc comment.
    ChartExportView {
        id: chartExportView
    }

    Rectangle {
        anchors.fill: parent
        color: AppTheme.surfaceMuted

        // Верхняя панель с вкладками
        Rectangle {
            id: topBarContainer
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 45
            color: AppTheme.surface // Фон панели

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: AppTheme.border
            }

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

                CustomTabButton {
                    id: btnWizard
                    btnTextContent: qsTr("Мастер настройки")
                    onClicked: loadPage(5)
                }

                CustomTabButton {
                    id: btnSdCard
                    btnTextContent: qsTr("SD-карта")
                    onClicked: loadPage(6)
                }
            }

            // Плавно скользящий индикатор активной вкладки
            Rectangle {
                id: tabIndicator
                readonly property Item currentButton: topBar.itemAt(topBar.currentIndex)
                height: 2
                radius: 1
                color: AppTheme.accent
                y: topBar.height - height
                x: currentButton ? currentButton.x : 0
                width: currentButton ? currentButton.width : 0

                Behavior on x {
                    NumberAnimation { duration: AppTheme.animationNormal; easing.type: Easing.OutCubic }
                }
                Behavior on width {
                    NumberAnimation { duration: AppTheme.animationNormal; easing.type: Easing.OutCubic }
                }
            }

        }

        // StackView для переключения страниц
        StackLayout {
            id: stack
            anchors.top: topBarContainer.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: footerBar.top
            currentIndex: 0

            MainPage {
                id: mainPage
                // onDataReceivedChanged: dataReceived === true ?
                //                            stack.currentIndex = 1 :
                //                            stack.currentIndex = 0
            }
            ChartsPage {
                id: chartsPage
                // Drives chartSurfaceReady inside ChartsPage.qml — see that
                // property's comment (Windows Chart.js rendering fix). Index 1
                // matches this StackLayout position, same convention loadPage()
                // already uses throughout this file.
                isActiveTab: stack.currentIndex === 1
            }
            // ReportsPage { id: reportsPage }
            DevicePage { id: devicePage }
            DaemonPage { id: daemonPage }
            HelpPage { id: helpPage }
            SetupWizardPage {
                id: setupWizardPage
                onFinished: loadPage(0)
            }
            SDCardPage { id: sdCardPage }
        }

        // Bottom footer -- shows the single-source-of-truth app version (see
        // ApplicationContext.appVersion / docs/claude/versioning.md). Not part of
        // the StackLayout's pages: always visible, regardless of active tab.
        Rectangle {
            id: footerBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 24
            color: AppTheme.surface

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: AppTheme.border
            }

            Text {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.rightMargin: 10
                color: AppTheme.textSecondary
                font.pixelSize: 11
                text: qsTr("Версия %1").arg(appContext.appVersion)
            }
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
            case 5:
                break
            case 6:
                break
        }
    }
}