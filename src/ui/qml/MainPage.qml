import QtQuick
import QtQuick.Controls
import fs_service.Services 1.0
import fs_service.Storage 1.0
import fs_service.Sensors
import fs_service.DeviceStates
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
        function onDisconnected() {
            connected = false;
            dataReceived = false;
        }
    }


    Rectangle {
        id: contentRect
        anchors.fill: parent
        color: "#f2f5f7"

        Rectangle {
            id: mainContent
            anchors.fill: parent
            anchors.margins: 10
            color: "#f2f5f7"
            radius: 10

            DisplayField {
                id: deviceNameIndicator
                labelText: qsTr("Устройство")
                implicitWidth: 100; implicitHeight: 40
                labelWidth: 90
                rectBorderColor: "#cccccc"
                rectColor: "#ffffff"
                rectRadius: 15
                contentsText: {
                    var device = root.device
                    if(device === "si3k")
                        return qsTr("СИ-3К")
                    else if(device === "102")
                        return qsTr("102")
                    else if(device === "212")
                        return qsTr("212")
                    else return " "
                    }
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.rightMargin: width + 10
                anchors.topMargin: 30
            }

            Column {
                anchors.top: deviceNameIndicator.bottom
                anchors.right: parent.right
                anchors.rightMargin: 20
                anchors.topMargin: 30
                Text {
                    text: qsTr("Состояние")
                    width: 70
                }

                Rectangle {
                    id: deviceStatusIndicator
                    implicitWidth: 180; implicitHeight: 40
                    color: "#ffffff"
                    radius: 15
                Text {
                    anchors.centerIn: parent
                    font.pointSize: 14
                    verticalAlignment: Text.AlignVCenter
                    text: {

                    var state = DeviceInfo.deviceState
                        switch(state) {
                        case DeviceStates.Sleeping:
                            return qsTr("Сон")
                        case DeviceStates.WaitingForCalibration:
                            return qsTr("Ожидание настройки")
                        case DeviceStates.WaitingForMeasurement:
                            return qsTr("Ожидание измерения")
                        case DeviceStates.Measurement:
                            return qsTr("Измерение")
                        case DeviceStates.Indication:
                            return qsTr("Индикация")
                        case DeviceStates.Setup:
                            return qsTr("Настройка")
                        case DeviceStates.Info:
                            return qsTr("Информация")
                        case DeviceStates.Pause:
                            return qsTr("Пауза")
                        case DeviceStates.AdjustTemp:
                            return qsTr("Настройка температур")
                        case DeviceStates.Confirmation:
                            return qsTr("Подтверждение")
                        case DeviceStates.Connection:
                            return qsTr("Подключено")
                        default:
                            return qsTr("Нет устройства")
                        }
                    }
                }

                }
            }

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

            CustomComboBox {
                id: intervalSelect
                anchors.bottom: tableLeft.top
                anchors.left: tableLeft.left
                width: 200
                height: 30
                enabled: tableLeft.isVisible
                visible: enabled
                dataModel: ["Ниже -18°C", "От -5°C до -18°C", "От +2°C до +8°C", "От +2°C до +15°C",
                            "От +2°C до +25°C", "От +2°C до +30°C", "От +8°C до +15°C", "От +8°C до +25°C",
                            "От +15°C до +25°C", "Не ниже 2°C"]
                onCurrentIndexChanged: {
                    tableIntervals.fillWithPresetValues(currentIndex)
                    console.log("Interval combobox's current index changed! New index: " + currentIndex)
                }

            }

            BouncyButton {
                id: readTableBtn

                // скорее всего сведется в одну кнопку для записи
                anchors.top: tableLeft.bottom
                anchors.margins: 20
                enabled: tableLeft.enabled
                visible: enabled
                anchors.horizontalCenter: tableLeft.horizontalCenter
                width: tableLeft.width / 4; height: 40
                text: qsTr("Прочитать")
                onClicked: {
                    Si3kTableManager.readRangeTable()
                }
            }

            BouncyButton {
                id: readViolationsBtn
                enabled: tableRight.enabled
                visible: enabled
                anchors.top: tableRight.bottom
                anchors.margins: 20
                width: tableRight.width / 4; height: 40
                text: qsTr("Прочитать")
                onClicked: {
                    Si3kTableManager.readViolationCounters()
                }

            }

            TableIntervals {
                id: tableLeft
                implicitWidth: 400; implicitHeight: 400
                isVisible: root.connected
                y: isVisible ? parent.y + 90 : 0
                x: parent.x + 50

            }

            // Таблица 2
            TableViolations {
                id: tableRight
                implicitWidth: 150; implicitHeight: 400
                isVisible: root.dataReceived
                y: isVisible ? parent.y + 90 : 0
                x: tableLeft.x + tableLeft.width + 50

            }


           BouncyButton {
                id: btnConnect
                height: 60
                width: 140
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height - 30 - height
                property int btnState: 0

                text:  {
                    switch(btnConnect.btnState) {
                    case 0: // Ready to connect
                        return qsTr("Подключиться")
                    case 1: // Connecting
                        return " "
                    case 2:	// ReadyToDownload
                        return qsTr("Загрузить")
                    case 3:	// Downloading
                        return " "
                    case 4:	// Downloaded
                        return qsTr("Отключиться")
                    default:
                        return qsTr("Ошибка")
                    }

                }

                Behavior on x {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.InOutQuad
                    }
                }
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
                    switch(btnConnect.btnState) {
                    case 0:		// Ready to connect
                        SerialDispatcher.searchWithAllProtocols()
                        connectionProgress.running = true
                        break
                    case 2: 	// Ready to download
                        SerialDispatcher.downloadData()
                        break
                    case 4:		// Downloaded
                        SerialDispatcher.closeActivePort()
                        btnState = 0 // back to ready to connect
                        break

                    }

                }
                Connections {
                    target: SerialDispatcher
                    function onDeviceFound(id) {
                        btnConnect.btnState = 2
                        connectionProgress.running = false
                    }
                    function onFailedToConnect() {
                        btnConnect.btnState = 0
                        connectionFailedSound.play()
                        connectionProgress.running = false
                    }
                    function onReadingStarted() {
                        loadingPopup.open()
                        btnConnect.btnState = 3
                        connectionProgress.running = true
                    }
                    function onReadingFinished() {
                        loadingPopup.close()
                        btnConnect.btnState = 4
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
