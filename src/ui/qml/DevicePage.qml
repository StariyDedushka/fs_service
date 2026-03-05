import QtQuick
import QtQuick.Controls
import fs_service.ViewModels 1.0
import fs_service.Services 1.0
import fs_service.Storage 1.0

Item {
    id: root
    Rectangle {
        anchors.fill: parent
        color: "#bbbbbb"

        // Сайдбар справа (только на главной странице)
        SideBar {
            id: sidebar
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom

            Item {
                id: sidebarContents
                opacity: parent.expanded ? 1 : 0
                enabled: parent.expanded
                Behavior on opacity {
                    NumberAnimation {
                        duration: 120
                        easing.type: "InOutQuad"
                    }
                }

                Column {
                    id: paramsColumn
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.topMargin: 50
                    anchors.leftMargin: 30
                    spacing: 15
                    LabeledField {
                        id: intervalField
                        labelText: qsTr("Интервал, мин.")
                        borderColor: "#999999"
                    }
                    LabeledField {
                        id: delayField
                        labelText: qsTr("Задержка, мин.")
                        borderColor: "#999999"
                    }

                    Label {
                        id: timezone
                        color: "black"
                        Connections {
                            target: DeviceInfo
                            function onTimezoneChanged() {
                                timezone.text = DeviceInfo.getTimezone()
                                console.log("Timezone change detected")
                            }
                        }

                    }
                    LabeledField {
                        id: date
                        labelText: qsTr("Дата")
                        borderColor: "#999999"
                        fieldMaxLength: 14
                        labelWidth: 60
                        fieldValidator: RegularExpressionValidator {
                            regularExpression: /^((((0[13578])|([13578])|(1[02]))[\/](([1-9])|([0-2][0-9])|(3[01])))|(((0[469])|([469])|(11))[\/](([1-9])|([0-2][0-9])|(30)))|((2|02)[\/](([1-9])|([0-2][0-9]))))[\/]\d{4}$|^\d{4}$/
                        }

                        onEdited: {
                            DeviceInfo.setDate(contents)
                        }
                    }

                    LabeledField {
                        id: time
                        labelText: qsTr("Время")
                        borderColor: "#999999"
                        fieldMaxLength: 14
                        labelWidth: 60
                        fieldValidator: RegularExpressionValidator {
                            regularExpression: /^[0-9]{1,2}:[0-9]{1,2}$/
                        }

                        onEdited: {
                            DeviceInfo.setTime(contents)
                        }
                    }
                    Button {
                        id: writeTime
                        background: Rectangle {
                            anchors.centerIn: parent
                            implicitWidth: 100
                            implicitHeight: 40
                            radius: 15
                            color: parent.down ? "#CCCCCC" : "#FFFFFF"
                            Text {
                                text: qsTr("Записать")
                                anchors.centerIn: parent
                            }
                        }

                        onClicked: {
                            var manager = SerialFactory.activeManager()
                            manager.writeDateTime()
                        }
                    }

                    Button {
                        id: writeTimeNow
                        background: Rectangle {
                            anchors.centerIn: parent
                            implicitWidth: 200
                            implicitHeight: 40
                            radius: 15
                            color: parent.down ? "#CCCCCC" : "#FFFFFF"
                            Text {
                                text: qsTr("Записать время компьютера")
                                anchors.centerIn: parent
                            }
                        }

                        onClicked: {
                            DeviceInfo.setDateTimeNow()
                            var manager = SerialFactory.activeManager()
                            manager.writeDateTime()
                        }
                    }
                    Rectangle {
                        id: rangesLower
                        color: "#EEEEEE"
                        implicitWidth: 120
                        implicitHeight: 40
                        radius: 15
                        Connections {
                            target: DeviceInfo
                            function onControlRangesChanged() {
                                lowerLimit.text = DeviceInfo.getControlRangeLower()
                                upperLimit.text = DeviceInfo.getControlRangeUpper()
                        }
                        }

                        Row {
                            anchors.centerIn: parent
                            Text {
                                id: lowerLimit
                                text: "1000"
                            }
                            Text {
                                id: upperLimit
                                text: "2000"
                            }
                        }
                    }
                    }
                }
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
                anchors.margins: 10
                height: 400
                width: 400

                model: TableModelIntervals {
                    id: tableLeftModel
                }

                delegate: Rectangle {
                    implicitWidth: tableLeft.width / tableLeftModel.columnCount()
                    implicitHeight: 40
                    color: (row % 2) == 0 ? "#FFFFFF" : "#F5F5F5"
                    border.width: 1
                    border.color: "#DDDDDD"
                    radius: 5
                    Row {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 10

                        Text {
                            width: parent.width * 0.2

                            text: column == 0 ? interval :
                                    column == 1 ? temperature :
                                    column == 2 ? error :
                                    column == 3 ? errorType : ""
                            }
                        }

                    }
                }

            // Таблица 2
            TableView {
                id: tableRight
                anchors.left: tableLeft.right
                anchors.top: parent.top
                anchors.margins: 10
                width: 200
                height: 400

                model: TableModelViolations {
                    id: tableRightModel
                }

                delegate: Rectangle {
                    implicitWidth: tableRight.width / tableRightModel.columnCount()
                    implicitHeight: 40
                    color: (row % 2) == 0 ? "#FFFFFF" : "#F5F5F5"
                    border.width: 1
                    border.color: "#DDDDDD"
                    radius: 5
                    Row {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 10

                        Text {
                            width: parent.width * 1
                            text: column == 0 ? counted :
                                    column == 1 ? total : ""
                        }

                    }
                }
            }

            // Кнопки загрузки/сохранения
            Row {
                id: saveLoadRow
                width: tableLeft.width
                anchors.horizontalCenter: tableLeft.horizontalCenter
                anchors.top: tableLeft.bottom
                anchors.topMargin: 40
                spacing: 20

                Button {
                    id: btnLoad
                    text: qsTr("Загрузить")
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
                    text: qsTr("Сохранить")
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
                    id: btnConnect
                    text: btnState ? qsTr("Отключиться") : qsTr("Подключиться")
                    property bool btnState: false
                    height: 40
                    width: 120

                    onClicked: {
                        if (!btnState) {
                            // Подключение: запускаем детектирование,
                            // результат придёт через activeManagerChanged
                            loadingPopup.open()
                            SerialFactory.downloadData()
                            btnState = true
                        } else {
                            // Отключение: активный менеджер уже известен
                            var mgr = SerialFactory.activeManager()
                            if (mgr) {
                                mgr.closeSerialPort()
                            }
                            btnState = false
                        }
                    }
                    background: Rectangle {
                        color: parent.down ? "#CCCCCC" : "#FFFFFF"
                        border.color: "#CCCCCC"
                        border.width: 1
                        radius: 15
                    }
                }
                    Popup {
                        id: loadingPopup
                        height: 200
                        width: 300
                        modal: true
                        focus: true
                        anchors.centerIn: root
                        closePolicy: Popup.NoAutoClose
                        property int counter: 0
                        property bool loading: false
                        onOpened: timeout.start()
                        Connections {
                               target: SerialFactory
                               function onActiveManagerChanged() {
                                   var mgr = SerialFactory.activeManager()
                                   if (mgr) {
                                       managerConnections.target = mgr
                                   }
                               }
                           }
                        onCounterChanged: {
                            console.log("Counter changed to " + counter)
                            switch(counter) {
                            case 1:
                                popupText.text = qsTr("Читаем контрольный диапазон...");
                                break;
                            case 2:
                                popupText.text = qsTr("Читаем серийный номер...");
                                break;
                            case 3:
                                popupText.text = qsTr("Читаем версию прошивки...");
                                break;
                            case 4:
                                popupText.text = qsTr("Читаем данные инспекций...");
                                break;
                            case 5:
                                popupText.text = qsTr("Читаем логи...");
                                break;
                            case 6:
                                popupText.text = qsTr("Чтение завершено!")
                                timeout.interval = 1500
                                timeout.start()
                                break;

                            }
                        }

                        Connections {
                               id: managerConnections
                               target: null  // устанавливается динамически
                               function onLogsReadFinished()         { loadingPopup.counter++; console.log("logs read finished") } // последний сигнал в списке чтения, не сбрасываем таймер
                               function onTimezoneReadFinished()     { loadingPopup.counter++; timeout.restart(); console.log("timezone read finished") }
                               function onSnReadFinished()           { loadingPopup.counter++; timeout.restart(); console.log("sn read finished") }
                               function onInspectionsReadFinished()  { loadingPopup.counter++; timeout.restart(); console.log("inspections read finished") }
                               function onControlRangeReadFinished() { loadingPopup.counter++; timeout.restart(); console.log("control range read finished") }
                               function onFwVersionReadFinished()    { loadingPopup.counter++; timeout.restart(); console.log("fw read finished") }
                           }

                        Timer {
                            id: timeout
                            onTriggered: loadingPopup.close()
                            interval: 10000
                        }

                        Column {
                            id: layout
                            anchors.centerIn: parent

                            ProgressBar {
                                id: progress
                                width: 200
                                height: 30
                                value: 1.0 / 6.0 * loadingPopup.counter
                                onValueChanged: { console.log("Progress bar value is " + value) }
                            }

                            Text {
                                id: popupText
                                text: qsTr("Читаем часовой пояс...")
                            }
                        }

                    }

                }
            }
        }
    }
