import QtQuick
import QtQuick.Controls
import fs_service.ViewModels 1.0
import fs_service.Services 1.0
import fs_service.Storage 1.0
import fs_service.Sensors
import QtMultimedia

Item {
    id: root
    property bool dataReceived: false
    property bool connected: false
    property string device: DeviceInfo.modelDevice

    Connections {
        target: SerialDispatcher
        function onLogsReadFinished() {
            dataReceived = true;
        }
        function onFailedToConnect() {
            dataReceived = false;
            connected = false;
        }
        function onDeviceFound(id) {
            connected = true;
        }
    }


    Rectangle {
        anchors.fill: parent
        color: "#f2f5f7"

        // Сайдбар справа (только на главной странице)
        // SideBar {
        //     id: sidebar
        //     anchors.right: parent.right
        //     anchors.top: parent.top
        //     anchors.bottom: parent.bottom

        //     Item {
        //         id: sidebarContents
        //         opacity: parent.expanded ? 1 : 0
        //         enabled: parent.expanded
        //         Behavior on opacity {
        //             NumberAnimation {
        //                 duration: 120
        //                 easing.type: "InOutQuad"
        //             }
        //         }
        //         }
        //     }


        // Основная область контента (слева от сайдбара)
        Rectangle {
            id: mainContent
            anchors.fill: parent
            anchors.margins: 10
            color: "#f2f5f7"
            radius: 10

            Rectangle {
                id: screenOutline
                width: display.width + 100; height: display.height + 45
                anchors.centerIn: display
                color: "#FFFFFF"
                border.color: "#909090"
                border.width: 2
                radius: 15
                visible: display.visible
            }

            DisplayScreen {
                id: display
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: 65
                width: 550
                height: 400
                enabled: {
                    if(DeviceInfo.modelDevice === "102" || DeviceInfo.modelDevice === "212")
                        return true
                    return false
                }
                visible: enabled
            }

            // Таблица 1
            TableView {
                id: tableLeft
                y: root.dataReceived ? parent.y + 40 : 0
                x: parent.x + 50
                opacity: root.dataReceived ? 1 : 0
                height: 400
                width: 400
                enabled: {
                    if(device === "si3k")
                        return true
                    else return false
                }
                visible: enabled
                Behavior on y {
                    NumberAnimation {
                        duration: 450
                        easing.type: Easing.InOutQuad
                    }
                }

                Behavior on opacity {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.InOutQuad
                    }
                }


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
                y: root.dataReceived ? parent.y + 40 : 0
                x: tableLeft.x + tableLeft.width + 30
                opacity: root.dataReceived ? 1 : 0
                height: 400
                width: 150
                enabled: {
                    if(device === "si3k")
                        return true
                    else return false
                }
                visible: enabled

                Behavior on y {
                    NumberAnimation {
                        duration: 450
                        easing.type: Easing.InOutQuad
                    }
                }

                Behavior on opacity {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.InOutQuad
                    }
                }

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
                x: root.connected ? parent.width / 2 - btnLoad.width / 2 : 0
                y: parent.height - 30 - btnLoad.height
                spacing: 20
                opacity: root.connected ? 1 : 0
                Behavior on opacity {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.InOutQuad
                    }
                }
                Behavior on x {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.InOutQuad
                    }
                }

                // BouncyButton {
                //     id: btnLoadSd
                //     text: btnState ? qsTr("Загрузка...") : qsTr("Загрузить с SD")
                //     width: 150
                //     height: 50
                //     property bool btnState: false

                //     onClicked: {
                //         if (!btnState) {
                //             root.dataReceived = false
                //             btnState = true
                //             // loadingPopup.open()
                //             SDReader.readLogs()
                //     }
                // }
                //     Connections {
                //         target: SDReader
                //         function onReadingFinished() {
                //             root.dataReceived = true
                //         }
                //     }

                // }

                BouncyButton {
                    id: btnLoad
                    text: btnState ? qsTr("Загрузка...") : qsTr("Загрузить")
                    width: 150
                    height: 50
                    property bool btnState: false

                    onClicked: {
                        if (!btnState) {
                            root.dataReceived = false
                            btnState = true
                            loadingPopup.open()
                            SerialDispatcher.downloadData()
                    }
                }
                    Connections {
                        target: loadingPopup
                        function onClosed() {
                            btnLoad.btnState = false
                        }
                    }
                    Connections {
                        target: SerialDispatcher
                        function onFailedToConnect() {
                            btnLoad.btnState = false
                        }
                    }
                }
            }

                BouncyButton {
                    id: btnConnect
                    text: !connectionProgress.running ? qsTr("Подключиться") : ""
                    x: parent.width / 2 - width / 2
                    y: parent.height - height - 30
                    property bool btnState: false
                    height: 60
                    width: 140
                    enabled: !btnState
                    opacity: btnState ? 0 : 1

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 200
                            easing.type: Easing.InOutQuad
                        }
                    }

                    BusyIndicator {
                        id: connectionProgress
                        running: false
                        anchors.centerIn: parent
                        width: 40; height: 40
                    }

                    onClicked: {
                        SerialDispatcher.searchWithAllProtocols()
                        connectionProgress.running = true
                    }
                    Connections {
                        target: SerialDispatcher
                        function onDeviceFound(id) {
                            btnConnect.btnState = true
                            connectionProgress.running = false
                        }
                        function onFailedToConnect() {
                            connectionFailedSound.play()
                            connectionProgress.running = false
                        }
                    }
                    SoundEffect {
                    id: connectionFailedSound
                    source: "qrc:/resources/sounds/error.wav"
                    volume: 0.8
                    }
                }

                Popup {
                    id: loadingPopup
                    height: 175
                    width: 350
                    modal: true
                    focus: true
                    y: 0
                    x: parent.width / 2 - width / 2
                    closePolicy: Popup.NoAutoClose
                    property int counter: 0
                    opacity: 0

                    onOpened: {
                        // timeout.start()
                        opacity = 1.0
                        y = parent.height / 2 - height / 2
                    }
                    Timer {
                        id: relocateTimer
                        interval: 300
                        onTriggered: {
                        loadingPopup.y = 0
                        stop()
                        loadingPopup.close()
                        }
                    }

                    Timer {
                        id: timeout
                        onTriggered: {
                        loadingPopup.y = root.height
                        loadingPopup.opacity = 0
                        stop()
                        relocateTimer.start()
                        }
                        interval: 3000
                    }

                    Behavior on opacity {
                        NumberAnimation {
                        duration: 300
                        easing: Easing.InOutCubic
                        }
                    }

                    Behavior on y {
                        SmoothedAnimation {
                        velocity: 400
                        easing: Easing.InOutCubic
                        }
                    }

                    SoundEffect {
                    id: downloadFinishedSound
                    source: "qrc:/resources/sounds/success.wav"
                    volume: 0.8
                    }

                    Connections {
                        target: SerialDispatcher
                        // handlers are listed in chronological order, descending
                        function onTimezoneReadFinished()       { loadingPopup.counter = 1; console.log("timezone read succesful") }
                        function onDateTimeReadFinished()		{ loadingPopup.counter = 2; console.log("date time read succesful") }
                        function onIntervalReadFinished()		{ loadingPopup.counter = 3; console.log("interval read succesful") }
                        function onStartDelayReadFinished()		{ loadingPopup.counter = 4; console.log("start delay read succesful") }
                        function onAllControlRangesReadFinished() { loadingPopup.counter = 5; console.log("control range read succesful") }
                        function onSerialNumberReadFinished()   { loadingPopup.counter = 6; console.log("sn read succesful") }
                        function onFirmwareVersionReadFinished(){ loadingPopup.counter = 7; console.log("fwversion read succesful") }
                        function onVerificationDateReadFinished(){ loadingPopup.counter = 8; console.log("verifications read succesful") }
                        function onLogsReadFinished()           { loadingPopup.counter = 9; console.log("logs read succesful") }
                        function onFailedToConnect()            { loadingPopup.close();   console.log("closing popup, failed to connect") }
                    }

                    onCounterChanged: {
                        switch(counter) {

                        case 1: popupText.text = qsTr("Читаем дату и время устройства..."); 	break
                        case 2: popupText.text = qsTr("Читаем интервал записи..."); 			break
                        case 3: popupText.text = qsTr("Читаем задержку перед измерением...");	break
                        case 4: popupText.text = qsTr("Читаем контрольный диапазон..."); 		break
                        case 5: popupText.text = qsTr("Читаем серийный номер...");       		break
                        case 6: popupText.text = qsTr("Читаем версию прошивки...");     		break
                        case 7: popupText.text = qsTr("Читаем данные инспекций...");    		break
                        case 8:
                            popupText.text = qsTr("Читаем логи...")
                            // timeout.interval = 15000
                            // timeout.start()
                            break
                        case 9:
                            popupText.text = qsTr("Чтение завершено!")
                            timeout.interval = 2000
                            timeout.start()
                            downloadFinishedSound.play()
                            busySpin.running = false
                            break
                        }
                        console.log("counter value: " + loadingPopup.counter)
                    }

                    Rectangle {
                        id: popupContent
                        color: "#DDDDDD"
                        anchors.centerIn: parent
                        width: parent.width; height: parent.height
                        Column {
                            anchors.centerIn: parent
                            width: parent.width
                            height: parent.height
                            spacing: 15
                            transform: Translate {
                                y: progress.value === 1 ? 20 : 40
                                Behavior on y {
                                    NumberAnimation {
                                        duration: 300
                                        easing.type: Easing.InOutCubic
                                    }
                                }
                            }

                            ProgressBar {
                                id: progress
                                implicitWidth: parent.width - 20
                                height: 15

                                x: 10
                                opacity: value === 1.0 ? 0 : 1
                                value: loadingPopup.counter / 9.0	// !!! change the constant to the number of current info retrieval steps !!!
                                Behavior on value {
                                    NumberAnimation {
                                        duration: 250
                                        easing.type: Easing.InOutCubic
                                    }
                                }
                                Behavior on opacity {
                                    NumberAnimation {
                                        duration: 150
                                        easing.type: Easing.InOutCubic
                                    }
                                }
                            }

                            Text {
                                id: popupText
                                font.pixelSize: 18
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: qsTr("Читаем часовой пояс...")
                            }
                            BusyIndicator {
                                id: busySpin
                                running: true
                                anchors.horizontalCenter: parent.horizontalCenter
                            }
                        }
                    }
                }
            }
        }
    }
