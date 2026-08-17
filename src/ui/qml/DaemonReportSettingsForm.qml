import QtQuick
import fs_service.Storage

Column {
    id: root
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
            color: AppTheme.textSecondary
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
            color: AppTheme.textSecondary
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
            color: AppTheme.textSecondary
            font.pixelSize: 14
            text: qsTr("Открыть приложение с включенным интерфейсом\nпри автозапуске фоновой утилитой")
        }
    }
}
