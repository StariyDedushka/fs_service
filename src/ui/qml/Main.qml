import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore
import QtMultimedia
import fs_service.Services
import fs_service.Storage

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

    // Settings write is verified (send-read-compare, see SerialManager::
    // verifySettingsWrite()) rather than assumed successful -- alert the user clearly
    // (sound + popup) when the device doesn't confirm what was sent. Lives here
    // (single Main.qml instance) rather than inside DevicePage.qml itself: DevicePage
    // is instantiated twice at once (the standalone "Устройство" tab and the copy
    // embedded in WizardStepConfigureDevice.qml, both kept alive simultaneously by
    // the StackLayout below), so a Connections block inside DevicePage.qml fired
    // twice per write -- one popup from each instance, both listening to the same
    // DeviceStatus signal.
    Connections {
        target: DeviceStatus
        function onSettingsWriteFinished(success, failedFields) {
            if (success) {
                settingsAppliedPopup.show(qsTr("Настройки успешно записаны и проверены"))
            } else {
                settingsWriteFailedSound.play()
                settingsFailedPopup.show(qsTr("Не удалось подтвердить запись настроек на устройство. Проверьте соединение и повторите попытку."))
            }
        }
    }

    SoundEffect {
        id: settingsWriteFailedSound
        source: "qrc:/resources/sounds/error.wav"
        volume: 0.8
    }

    StatusPopup {
        id: settingsAppliedPopup
        isSuccess: true
    }

    StatusPopup {
        id: settingsFailedPopup
        isSuccess: false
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

    // First-run report folder prompt. The customer's complaint R0: reports were
    // silently written into a "reports" folder next to the installed program on C:,
    // which testers couldn't find. Ask once, remember the answer in config.ini
    // (Settings.reportDirectory); changeable later from the report settings panel.
    FolderDialog {
        id: reportFolderDialog
        title: qsTr("Выберите папку для сохранения отчётов")
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)

        onAccepted: Settings.reportDirectory = main.localPath(selectedFolder)
    }

    // FolderDialog returns a file:// URL; convert it to a native path without
    // dragging in a C++ helper (Windows "file:///C:/..." drops the leading slash,
    // POSIX "file:///home/..." keeps it).
    function localPath(url) {
        var path = url.toString().replace(/^file:\/\//, "")
        if (/^\/[A-Za-z]:/.test(path))
            path = path.substring(1)
        return decodeURIComponent(path)
    }

    Component.onCompleted: {
        if (Settings.reportDirectory === "")
            reportFolderDialog.open()
    }

    // Функция для переключения страниц
    function loadPage(pageIndex) {
        stack.currentIndex = pageIndex
        // Keeps the tab bar's highlighted button (and tabIndicator, which tracks
        // topBar.currentIndex) in sync when the page changes programmatically rather
        // than by the user clicking a tab -- e.g. SetupWizardPage.onFinished calling
        // loadPage(0) previously left the "Мастер настройки" tab looking active even
        // though the stack had already moved to "Главная".
        topBar.currentIndex = pageIndex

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