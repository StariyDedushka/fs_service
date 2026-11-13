import QtQuick
import QtQuick.Controls
import fs_service.Services 1.0
import fs_service.Storage 1.0
import fs_service.Sensors
import fs_service.DeviceStates
import QtMultimedia

Item {
    id: root
    // Broader than DeviceStatus.dataReady alone -- also unlocks after a SD-card
    // import, which is architecturally independent of any live connection and never
    // fires SerialProtocolDispatcher.logsReadFinished. The live-device half is no
    // longer independently tracked here: DeviceStatus.dataReady is the single
    // backend-driven source for it (correctly reset on disconnect/failedToConnect via
    // resetDeviceStatus()), so this is a pure derived binding, not imperative state.
    property bool dataReceived: DeviceStatus.dataReady || root.sdDataReceived
    property bool sdDataReceived: false
    property bool connected: false
    property string device: DeviceStatus.modelDevice
    // Feedback for the SI-3K range-table read (auto-preload on connect AND the
    // "Прочитать" button): without this the table just sat on the previous/default
    // values with no indication whether a read was running, succeeded or failed.
    property bool tableReadInProgress: false
    property bool tableReadSucceeded: false
    property bool tableReadFailed: false
    property int tableReadRows: 0

    Connections {
        target: SerialDispatcher
        function onFailedToConnect() {
            root.sdDataReceived = false;
            connected = false;
        }
        function onDeviceFound(id) {
            connected = true;
            tableRight.violationsFailed = false;
            tableRight.violationsResultReady = false;
            root.tableReadInProgress = false;
            root.tableReadSucceeded = false;
            root.tableReadFailed = false;
            root.tableReadRows = 0;
            // SI-3K keeps its per-slot range table and violation counters in separate
            // EEPROM areas; nothing read them automatically, so a daemon-launched
            // session showed the default preset table until the user pressed
            // "Прочитать". Pull both as soon as the device is identified.
            if (id === "si3k") {
                Si3kTableGateway.preloadTableData()
                Si3kTableGateway.readViolationCounters()
            }
        }
        function onDisconnected() {
            connected = false;
            root.sdDataReceived = false;
            tableRight.violationsFailed = false;
            tableRight.violationsResultReady = false;
            root.tableReadInProgress = false;
            root.tableReadSucceeded = false;
            root.tableReadFailed = false;
            root.tableReadRows = 0;
        }
    }

    // A successful SD import populates LogRepository exactly like a serial read does —
    // the "Журналы и графики" tab should unlock the same way.
    Connections {
        target: SDManager
        function onLogDataReady(data) {
            root.sdDataReceived = true;
        }
    }


    Rectangle {
        id: contentRect
        anchors.fill: parent
        color: AppTheme.surfaceMuted

        Rectangle {
            id: mainContent
            anchors.fill: parent
            anchors.margins: 10
            color: AppTheme.surfaceMuted
            radius: AppTheme.radiusCard

            Column {
                id: statusPanel
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: AppTheme.spacingLarge
                spacing: AppTheme.spacingMedium

                // Both pairs share one layout: a small grayish label on top, the
                // actual value in a bordered box directly beneath it.
                Column {
                    spacing: AppTheme.spacingXSmall

                    Text {
                        text: qsTr("Устройство")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }

                    Rectangle {
                        id: deviceNameIndicator
                        implicitWidth: 180; implicitHeight: 40
                        color: AppTheme.surface
                        border.width: 1
                        border.color: AppTheme.border
                        radius: AppTheme.radiusControl

                        Text {
                            anchors.centerIn: parent
                            font.pixelSize: 19
                            color: AppTheme.textPrimary
                            verticalAlignment: Text.AlignVCenter
                            text: {
                                if(device === "si3k")
                                    return qsTr("СИ-3К")
                                else if(device === "102")
                                    return qsTr("102")
                                else if(device === "212")
                                    return qsTr("212")
                                else return " "
                            }
                        }
                    }
                }

                Column {
                    spacing: AppTheme.spacingXSmall

                    Text {
                        text: qsTr("Состояние")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.fontSecondary
                    }

                    Rectangle {
                        id: deviceStatusIndicator
                        implicitWidth: 180; implicitHeight: 40
                        color: AppTheme.surface
                        border.width: 1
                        border.color: AppTheme.border
                        radius: AppTheme.radiusControl

                        Text {
                            anchors.centerIn: parent
                            font.pixelSize: 19
                            color: AppTheme.textPrimary
                            verticalAlignment: Text.AlignVCenter
                            // NOTE: was previously computed inside Component.onCompleted
                            // (a signal handler, not a binding) and bound to Text's own
                            // built-in `state` property by mistake — the indicator always
                            // rendered blank. Fixed to a real reactive property binding.
                            text: {
                                var st = DeviceStatus.deviceState
                                if(st === DeviceState.WaitingForCalibration)
                                    return qsTr("Ожидание/настройка")
                                else if(st === DeviceState.Measurement)
                                    return qsTr("Измерение")
                                else
                                    return qsTr("Нет подключения")
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: screenOutline
                width: display.width + 100; height: display.height + 45
                anchors.centerIn: display
                color: AppTheme.surface
                border.color: AppTheme.surfaceAltBorder
                border.width: 2
                radius: AppTheme.radiusCard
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
                    if(DeviceStatus.modelDevice === "102" || DeviceStatus.modelDevice === "212")
                        return true
                    return false
                }
                visible: enabled
            }

            CustomComboBox {
                id: intervalSelect
                anchors.bottom: tableLeft.top
                anchors.left: tableLeft.left
                anchors.bottomMargin: 20
                width: 200
                height: 30
                enabled: tableLeft.isVisible
                visible: enabled
                dataModel: ["Ниже -18°C", "От -5°C до -18°C", "От +2°C до +8°C", "От +2°C до +15°C",
                            "От +2°C до +25°C", "От +2°C до +30°C", "От +8°C до +15°C", "От +8°C до +25°C",
                            "От +15°C до +25°C", "Не ниже 2°C"]
                onCurrentIndexChanged: {
                    tableIntervals.fillWithPresetValues(currentIndex)
                    root.tableReadSucceeded = false
                    root.tableReadFailed = false
                    root.tableReadRows = 0
                    console.log("Interval combobox's current index changed! New index: " + currentIndex)
                }

            }

            BouncyButton {
                id: readTableBtn

                width: tableLeft.width / 2; height: 40
                anchors.top: tableLeft.bottom
                anchors.left: tableLeft.left
                enabled: tableLeft.enabled && !root.tableReadInProgress
                topLeftRadius: 0
                topRightRadius: 0
                bottomRightRadius: 0
                visible: enabled
                text: qsTr("Прочитать")
                onClicked: {
                    Si3kTableGateway.preloadTableData()
                }
            Rectangle {
                id: tableBtnDivider
                width: 2; height: readTableBtn.height
                color: AppTheme.controlIdleBorder
                anchors.left: readTableBtn.right
            }
            }
            BouncyButton {
                id: writeTableBtn

                width: tableLeft.width / 2; height: 40
                anchors.top: tableLeft.bottom
                topLeftRadius: 0
                topRightRadius: 0
                bottomLeftRadius: 0
                anchors.left: readTableBtn.right
                enabled: tableLeft.enabled
                visible: enabled
                text: qsTr("Записать")
                onClicked: {
                    Si3kTableGateway.writeDataToTable(tableIntervals.data())
                }
            }

            BouncyButton {
                id: readViolationsBtn
                // Gated on violationsResultReady (an actual result has arrived), not
                // a flag this button's own click handler sets -- readViolationCounters()
                // is also called from the main "Загрузить" download flow (btnConnect's
                // case 2 below), completely independent of this button ever being
                // clicked. Tracking "checked" only from this button's own onClicked
                // meant a result arriving via that other path never hid this button,
                // leaving it visible on top of the result text once one appeared.
                enabled: tableRight.isVisible && !tableRight.violationsResultReady
                visible: enabled
                anchors.centerIn: tableRight
                width: 120; height: 50
                text: qsTr("Прочитать")
                onClicked: {
                    Si3kTableGateway.readViolationCounters()
                }
            }

            // Shown instead of the button once a check has completed and found
            // nothing -- same spot, styled to read as inactive/informational rather
            // than as another actionable control. Gated on violationsResultReady --
            // tableRight.rows is already 0 before the read even starts (the table
            // starts empty), so checking rows === 0 alone made this text appear
            // instantly on click, before any real result existed, and never got
            // corrected to the failure text below if the read then actually failed.
            Text {
                anchors.centerIn: tableRight
                visible: device === "si3k" && tableRight.violationsResultReady && !tableRight.violationsFailed && tableRight.rows === 0
                color: "#444444"
                font.pixelSize: 14
                horizontalAlignment: Text.AlignHCenter
                width: tableRight.width - 16
                wrapMode: Text.WordWrap
                text: qsTr("Данные нарушений не обнаружены")
            }

            // Shown instead of the button when the read itself failed (no/bad device
            // response) -- distinct from the "checked, found nothing" text above.
            Text {
                anchors.centerIn: tableRight
                visible: device === "si3k" && tableRight.violationsResultReady && tableRight.violationsFailed
                color: "#444444"
                font.pixelSize: 14
                horizontalAlignment: Text.AlignHCenter
                width: tableRight.width - 16
                wrapMode: Text.WordWrap
                text: qsTr("Таблица нарушений не найдена")
            }

            // Both a genuine failure and a genuine (possibly empty) result now come
            // through explicit signals on Si3kTableGateway -- not inferred from the
            // model resetting or from row count, both of which are indistinguishable
            // from "nothing has happened yet" while a read is still in flight.
            Connections {
                target: Si3kTableGateway
                function onRangeTableReadStarted() {
                    root.tableReadInProgress = true
                    root.tableReadSucceeded = false
                    root.tableReadFailed = false
                }
                function onRangeTableReadFinished(rows) {
                    root.tableReadInProgress = false
                    root.tableReadSucceeded = true
                    root.tableReadFailed = false
                    root.tableReadRows = rows
                }
                function onRangeTableReadFailed() {
                    root.tableReadInProgress = false
                    root.tableReadSucceeded = false
                    root.tableReadFailed = true
                }
                function onViolationCountersReadFinished(count) {
                    tableRight.violationsResultReady = true
                    if (count === 0) {
                        noViolationsPopup.show(qsTr("Данные нарушений не обнаружены"))
                    }
                }
                function onViolationCountersReadFailed() {
                    tableRight.violationsResultReady = true
                    tableRight.violationsFailed = true
                    connectionFailedSound.play()
                }
            }

            TableIntervals {
                id: tableLeft
                implicitWidth: 400; implicitHeight: 400
                isVisible: device === "si3k" && root.connected

                y: isVisible ? parent.y + 90 : 0
                x: parent.x + 50

            }

            // Loading feedback over the table itself: the auto-preload on connect and
            // the "Прочитать" button both go through the worker thread, which takes
            // several seconds (12 EEPROM reads). Without this the UI looked frozen.
            Rectangle {
                id: tableReadOverlay
                anchors.fill: tableLeft
                visible: root.tableReadInProgress
                z: 10
                color: Qt.rgba(1, 1, 1, 0.85)
                radius: AppTheme.radiusCard

                Column {
                    anchors.centerIn: parent
                    spacing: AppTheme.spacingSmall

                    BusyIndicator {
                        anchors.horizontalCenter: parent.horizontalCenter
                        running: tableReadOverlay.visible
                        width: 48
                        height: 48
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Чтение таблицы с прибора…")
                        color: AppTheme.textPrimary
                        font.pixelSize: AppTheme.fontSecondary
                    }
                }
            }

            // Result feedback under the table buttons: green success with the row
            // count, red failure, grey while running.
            Text {
                id: tableReadStatus
                anchors.top: readTableBtn.bottom
                anchors.topMargin: 6
                anchors.left: tableLeft.left
                width: tableLeft.width
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: AppTheme.fontSecondary
                color: root.tableReadFailed ? "#c62828"
                                            : root.tableReadSucceeded ? "#2e7d32"
                                                                      : AppTheme.textSecondary
                text: root.tableReadInProgress
                      ? qsTr("Чтение таблицы…")
                      : root.tableReadFailed
                        ? qsTr("Не удалось прочитать таблицу")
                        : root.tableReadSucceeded
                          ? qsTr("Таблица прочитана (%1 строк)").arg(root.tableReadRows)
                          : ""
            }

            // Таблица 2
            TableViolations {
                id: tableRight
                implicitWidth: 150; implicitHeight: 400
                // Neither is tied to isVisible by a binding -- explicitly reset back
                // to false on disconnect/failed-connect below (root's top Connections
                // block), so a later reconnect gets the button back instead of it
                // staying permanently used-up from an earlier session.
                property bool violationsFailed: false
                // True only once an actual result (success or failure) has arrived --
                // drives both hiding readViolationsBtn and showing the right text.
                // Deliberately not driven by that button's own onClicked: reading
                // violation counters is also triggered from the main "Загрузить"
                // download flow, independent of this button ever being clicked.
                property bool violationsResultReady: false
                isVisible: device === "si3k" && root.dataReceived
                y: isVisible ? parent.y + 90 : 0
                x: tableLeft.x + tableLeft.width + 50

            }


           BouncyButton {
                id: btnConnect
                height: 60
                width: 140
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 40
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
                        btnState = 1
                        connectionProgress.running = true
                        break
                    case 2: 	// Ready to download
                        SerialDispatcher.downloadData()
                        if (device === "si3k")
                            Si3kTableGateway.readViolationCounters()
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
                        connectFailedPopup.show(qsTr("Не удалось подключиться к устройству"))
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
                height: 230
                width: 360
                modal: true
                focus: true
                y: 0
                x: parent.width / 2 - width / 2
                closePolicy: Popup.NoAutoClose
                property int counter: 0
                readonly property int totalReadSteps: 9
                opacity: 0

                // Explicitly transparent rather than left at the style default: the
                // visible "card" look already comes entirely from popupContent below,
                // but leaving the Popup's own background unset meant it fell back to
                // whatever Qt Quick Controls' active style draws behind/around that --
                // on Windows specifically this showed up as a black border around the
                // popup that never appeared on Linux (the two platforms' style
                // defaults for an unstyled Popup background aren't guaranteed to
                // match). Matches this session's established rule: no control should
                // rely on an unthemed style default for something visibly onscreen.
                background: Item {}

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

                // Progress steps mirror SerialManager::updateAllData()'s read order.
                // Split across three Connections blocks matching who actually owns each
                // signal now: DeviceStatus for device-parameter reads, LogRepository for
                // inspections, SerialDispatcher for the overall operation's start/end.
                Connections {
                    target: DeviceStatus
                    function onTimezoneShiftChanged()    { loadingPopup.counter = 1; console.log("timezone read succesful") }
                    function onDateTimeChanged()         { loadingPopup.counter = 2; console.log("date time read succesful") }
                    function onMeasureIntervalChanged()  { loadingPopup.counter = 3; console.log("interval read succesful") }
                    function onStartDelayChanged()       { loadingPopup.counter = 4; console.log("start delay read succesful") }
                    function onAllControlRangesRead()    { loadingPopup.counter = 5; console.log("control range read succesful") }
                    function onSnChanged()               { loadingPopup.counter = 6; console.log("sn read succesful") }
                    function onFwVersionChanged()        { loadingPopup.counter = 7; console.log("fwversion read succesful") }
                }
                Connections {
                    target: LogRepository
                    function onInspectionDatesChanged()  { loadingPopup.counter = 8; console.log("Inspections read succesful") }
                }
                Connections {
                    target: SerialDispatcher
                    function onLogsReadFinished() {
                        loadingPopup.counter = 9
                        console.log("logs read succesful")
                        downloadSuccessPopup.show(qsTr("Данные успешно загружены"))
                    }
                    function onFailedToConnect()         { loadingPopup.close();   console.log("closing popup, failed to connect") }
                    function onLogsReadFailed() {
                        loadingPopup.close()
                        console.log("closing popup, failed to download")
                        downloadFailedPopup.show(qsTr("Не удалось загрузить данные с устройства"))
                        connectionFailedSound.play()
                    }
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
                    color: AppTheme.surface
                    border.width: 1
                    border.color: AppTheme.border
                    radius: AppTheme.radiusCard
                    clip: true
                    anchors.centerIn: parent
                    width: parent.width; height: parent.height

                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 48
                        spacing: 16

                        ProgressIndicator {
                            id: progress
                            width: parent.width
                            value: loadingPopup.counter / loadingPopup.totalReadSteps
                            opacity: value === 1.0 ? 0 : 1
                            Behavior on opacity {
                                NumberAnimation {
                                    duration: 150
                                    easing.type: Easing.InOutCubic
                                }
                            }
                        }

                        Text {
                            id: popupText
                            font.pixelSize: 17
                            color: AppTheme.textPrimary
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("Читаем часовой пояс...")
                        }
                        BusyIndicator {
                            id: busySpin
                            running: true
                            width: 36; height: 36
                            anchors.horizontalCenter: parent.horizontalCenter
                        }
                    }
                }
            }

            StatusPopup {
                id: downloadSuccessPopup
                isSuccess: true
            }

            StatusPopup {
                id: connectFailedPopup
                isSuccess: false
            }

            StatusPopup {
                id: downloadFailedPopup
                isSuccess: false
            }

            // No violations found is a good outcome, not a failure -- styled as success.
            StatusPopup {
                id: noViolationsPopup
                isSuccess: true
            }
            }
        }
}
