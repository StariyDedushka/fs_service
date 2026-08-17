import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property int currentStep: 0
    readonly property int stepCount: 6
    readonly property var stepTitles: [
        qsTr("Начало"),
        qsTr("Подключение"),
        qsTr("Чтение данных"),
        qsTr("Настройка"),
        qsTr("Отчёты"),
        qsTr("Готово")
    ]

    // Each step exposes its own `canProceed` — read the current one here.
    readonly property bool currentCanProceed: {
        switch (root.currentStep) {
        case 0: return stepWelcome.canProceed
        case 1: return stepConnect.canProceed
        case 2: return stepDownload.canProceed
        case 3: return stepConfigure.canProceed
        case 4: return stepReports.canProceed
        case 5: return stepSummary.canProceed
        default: return true
        }
    }

    signal finished()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 15

        RowLayout {
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                font.pixelSize: 20
                color: AppTheme.textPrimary
                text: qsTr("Мастер настройки")
            }

            Text {
                font.pixelSize: 14
                color: AppTheme.textSecondary
                text: qsTr("Закрыть мастер")
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.currentStep = 0
                        root.finished()
                    }
                }
            }
        }

        // Step indicator
        Row {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            spacing: 10

            Repeater {
                model: root.stepTitles
                delegate: Row {
                    spacing: 10
                    Rectangle {
                        width: 28; height: 28
                        radius: 14
                        anchors.verticalCenter: parent.verticalCenter
                        color: index === root.currentStep ? AppTheme.accent
                               : (index < root.currentStep ? AppTheme.success : AppTheme.border)
                        Text {
                            anchors.centerIn: parent
                            color: "white"
                            font.pixelSize: 13
                            text: index < root.currentStep ? "✓" : (index + 1)
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        font.pixelSize: 13
                        color: index === root.currentStep ? AppTheme.accent : AppTheme.textSecondary
                        text: modelData
                        visible: index === root.currentStep
                    }
                }
            }
        }

        StackLayout {
            id: stepStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentStep

            WizardStepWelcome { id: stepWelcome }
            WizardStepConnect { id: stepConnect }
            WizardStepDownload { id: stepDownload }
            WizardStepConfigureDevice { id: stepConfigure }
            WizardStepReportSettings { id: stepReports }
            WizardStepSummary { id: stepSummary }
        }

        RowLayout {
            Layout.fillWidth: true

            BouncyButton {
                width: 140; height: 55
                text: qsTr("Назад")
                enabled: root.currentStep > 0
                onClicked: root.currentStep -= 1
            }

            Item { Layout.fillWidth: true }

            BouncyButton {
                width: 140; height: 55
                text: root.currentStep === root.stepCount - 1 ? qsTr("Готово") : qsTr("Далее")
                enabled: root.currentCanProceed
                onClicked: {
                    if (root.currentStep === root.stepCount - 1) {
                        root.currentStep = 0
                        root.finished()
                    } else {
                        root.currentStep += 1
                    }
                }
            }
        }
    }
}
