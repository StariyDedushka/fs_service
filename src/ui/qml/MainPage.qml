import QtQuick
import QtQuick.Controls
import fs_service.ViewModels 1.0
import fs_service.Services 1.0
import fs_service.Storage 1.0

Item {
    id: root
    property bool dataReceived: false
    property bool connected: false
    Connections {
        target: SerialProxy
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
                            DeviceInfo.storage.setDateTimeNow()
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
                                lowerLimit.text = DeviceInfo.activeStorage().getControlRangeLower("temp")
                                upperLimit.text = DeviceInfo.activeStorage().getControlRangeUpper("temp")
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
                y: root.dataReceived ? parent.y + 40 : 0
                x: parent.x + 50
                opacity: root.dataReceived ? 1 : 0
                height: 400
                width: 400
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
                x: root.connected ? parent.width / 2 - (btnLoad.width + btnSave.width) / 2 : 0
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

                Button {
                    id: btnLoad
                    text: btnState ? qsTr("Загрузка...") : qsTr("Загрузить")
                    width: 150
                    height: 50
                    property bool btnState: false

                    background: Rectangle {
                        color: parent.down ? "#CCCCCC" : "#FFFFFF"
                        border.color: "#CCCCCC"
                        border.width: 1
                        radius: 15
                    }
                    onClicked: {
                        if (!btnState) {
                            root.dataReceived = false
                            btnState = true
                            loadingPopup.open()
                            SerialFactory.downloadData()
                    }
                }
                    Connections {
                        target: loadingPopup
                        function onClosed() {
                            btnLoad.btnState = false
                        }
                    }
                    Connections {
                        target: SerialProxy
                        function onFailedToConnect() {
                            btnLoad.btnState = false
                        }
                    }
                }
                Button {
                    id: btnSave
                    text: qsTr("Сохранить")
                    width: 150
                    height: 50

                    background: Rectangle {
                        color: parent.down ? "#CCCCCC" : "#FFFFFF"
                        border.color: "#CCCCCC"
                        border.width: 1
                        radius: 15
                    }
                }




                    Timer {
                        id: timeout
                        interval: 3000
                        onTriggered: loadingPopup.close()
                    }

                }

                Button {
                    id: btnConnect
                    text: qsTr("Подключиться")
                    x: parent.width / 2 - width / 2
                    y: parent.height - height - 30
                    property bool btnState: false
                    height: down ? 50 : 60
                    width: down ? 130 : 140
                    enabled: !btnState
                    opacity: btnState ? 0 : 1

                    Behavior on width {
                        NumberAnimation {
                            duration: 120
                            easing.type: Easing.InOutQuad
                        }
                    }

                    Behavior on height {
                        NumberAnimation {
                            duration: 120
                            easing.type: Easing.InOutQuad
                        }
                    }

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 200
                            easing.type: Easing.InOutQuad
                        }
                    }

                    onClicked: {
                        SerialFactory.connectToDevice()
                    }
                    Connections {
                        target: SerialProxy
                        function onDeviceFound(id) {
                            btnConnect.btnState = true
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
                    height: 150
                    width: 300
                    modal: true
                    focus: true
                    anchors.centerIn: parent
                    closePolicy: Popup.NoAutoClose
                    property int counter: 0

                    onOpened: timeout.start()

                    onClosed: { counter = 0 }

                    Connections {
                        target: SerialProxy
                        function onTimezoneReadFinished()     { loadingPopup.counter++; timeout.restart(); console.log("timezone read succesful") }
                        function onControlRangeReadFinished() { loadingPopup.counter++; timeout.restart(); console.log("control range read succesful") }
                        function onSnReadFinished()           { loadingPopup.counter++; timeout.restart(); console.log("sn read succesful") }
                        function onFwVersionReadFinished()    { loadingPopup.counter++; timeout.restart(); console.log("fwversion read succesful") }
                        function onInspectionsReadFinished()  { loadingPopup.counter++; timeout.restart(); console.log("inspections read succesful") }
                        function onLogsReadFinished()         { loadingPopup.counter++; console.log("logs read succesful") }
                        function onFailedToConnect()          { loadingPopup.close();   console.log("closing popup, failed to connect") }
                    }

                    onCounterChanged: {
                        switch(counter) {
                        case 1: popupText.text = qsTr("Читаем контрольный диапазон..."); break
                        case 2: popupText.text = qsTr("Читаем серийный номер...");       break
                        case 3: popupText.text = qsTr("Читаем версию прошивки...");      break
                        case 4: popupText.text = qsTr("Читаем данные инспекций...");     break
                        case 5:
                            popupText.text = qsTr("Читаем логи...")
                            timeout.interval = 10000
                            timeout.start()
                            break
                        case 6:
                            popupText.text = qsTr("Чтение завершено!")
                            timeout.interval = 2000
                            timeout.start()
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
                                height: 30
                                x: 10
                                opacity: value === 1.0 ? 0 : 1
                                value: loadingPopup.counter / 6.0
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
                        }

                    }

                }
            }
        }
    }
