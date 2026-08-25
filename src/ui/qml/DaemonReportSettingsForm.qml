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

    Column {
        LabeledCheckbox {
            id: checkOsAutostart
            labelText: qsTr("Запускать при загрузке системы")
            checked: Autostart.osAutostartEnabled
            onCheckedChanged: {
                Autostart.osAutostartEnabled = checked
            }
        }
        Text {
            id: osAutostartHint
            color: AppTheme.textSecondary
            font.pixelSize: 14
            text: qsTr("Фоновая утилита будет запускаться автоматически\nпри входе в систему")
        }
    }
}
