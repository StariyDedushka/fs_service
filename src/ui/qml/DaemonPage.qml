import QtQuick
import fs_service.Storage

Item {
    id: root

    Rectangle {
        id: background
        width: root.width - root.width * 0.05; height: root.height - root.height * 0.05
        anchors.centerIn: parent
        color: "#dddddd"
        radius: 15

        Rectangle {
            id: rectLeft
            width: 500
            radius: 15
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 15
            color: "#abcee6"

            Column {
                id: columnLeft
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: 20
                spacing: 10
                Column {
                    LabeledCheckbox {
                        id: checkDaemonGenReport
                        labelText: qsTr("Отчет при запуске")
                        checked: Settings.daemonGenReport
                        checkboxScale: 1.5
                        onCheckedChanged: {
                            Settings.daemonGenReport = checked
                        }
                    }
                    Text {
                        id: genReportHint
                        color: "#777777"
                        font.pixelSize: 14
                        text: qsTr("Сгенерировать отчет при автозапуске фоновой утилитой")
                    }
                    }

                Column {
                    LabeledCheckbox {
                        id: checkDaemonGenTable
                        labelText: qsTr("Таблица при запуске")
                        checked: Settings.daemonGenTable
                        checkboxScale: 1.5
                        onCheckedChanged: {
                            Settings.daemonGenTable = checked
                        }
                    }
                    Text {
                        id: genTableHint
                        font.pixelSize: 14
                        color: "#777777"
                        text: qsTr("Сгенерировать таблицу при автозапуске фоновой утилитой")
                    }

                }
                Column {
                    LabeledCheckbox {
                        id: checkLaunchGui
                        labelText: qsTr("Запуск с интерфейсом")
                        checked: Settings.daemonLaunchGui
                        checkboxScale: 1.5
                        onCheckedChanged: {
                            Settings.daemonLaunchGui = checked
                        }
                    }
                    Text {
                        id: launchGuiHint
                        color: "#777777"
                        font.pixelSize: 14
                        text: qsTr("Открыть приложение с включенным интерфейсом\nпри автозапуске фоновой утилитой")
                    }

                }


            }

        }

    }
}
