import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

TextField {
    id: dateTimeInput

    // Свойства для настройки формата
    property string mask: "##.##.#### ##:##"  // DD.MM.YYYY HH:MM
    property string placeholder: "_"
    property bool autoAdvance: true

    // Свойство для хранения отформатированной строки
    readonly property string formattedDateTime: formatDateTimeString()

    // Ссылка на информационный класс (устанавливается извне)
    property var storageObject: null

    // Внутреннее хранение значений
    readonly property string rawValue: internalStripMask(text)
    property date dateValue

    // Сигналы
    signal dateTimeChanged(date newDate)
    signal dateTimeStringChanged(string formattedString)
    signal dateTimeAccepted(string formattedString)  // Новый сигнал при подтверждении

    // Настройки внешнего вида
    // Explicit text color -- without it this fell back to the active style's
    // default TextField text color, which isn't guaranteed to match across
    // platforms (confirmed unreadable: white-on-white on Windows). Same rule this
    // session already applied to Popup backgrounds: no control should rely on an
    // unthemed style default for something visibly onscreen.
    color: AppTheme.textPrimary
    font.pixelSize: 14
    font.family: "monospace"
    horizontalAlignment: TextInput.AlignHCenter
    maximumLength: mask.length
    inputMethodHints: Qt.ImhDigitsOnly
    selectByMouse: true

    // Плейсхолдер с маской
    Text {
        anchors.fill: parent
        anchors.margins: parent.leftPadding
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        font: parent.font
        color: AppTheme.textPlaceholder
        text: mask.replace(/#/g, placeholder)
        visible: !dateTimeInput.text && !dateTimeInput.activeFocus
    }

    // Валидатор для ввода только цифр
    validator: RegularExpressionValidator {
        regularExpression: /^[0-9]*$/
    }

    // Обработка ввода с автоматической вставкой разделителей (только маскирование)
    onTextChanged: {
        if (text.length > 0) {
            let formatted = applyMask(text)
            if (formatted !== text) {
                text = formatted
                return
            }
        }
    }

    // Обработка клавиш
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) {
            if (cursorPosition > 0 && mask[cursorPosition - 1] !== '#') {
                cursorPosition = findPreviousDigit(cursorPosition - 1)
                event.accepted = true
            }
        } else if (event.key === Qt.Key_Left) {
            let newPos = findPreviousDigit(cursorPosition - 1)
            if (newPos >= 0) {
                cursorPosition = newPos
                event.accepted = true
            }
        } else if (event.key === Qt.Key_Right) {
            let newPos = findNextDigit(cursorPosition + 1)
            if (newPos < mask.length) {
                cursorPosition = newPos
                event.accepted = true
            }
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            // При нажатии Enter проверяем и отправляем
            validateAndSubmit()
            event.accepted = true
        }
    }

    // Функция валидации и отправки
    function validateAndSubmit() {
        let clean = rawValue

        // Проверяем, что введены все цифры
        if (clean.length !== 12) {
            showError("Введите полную дату и время (ДД.ММ.ГГГГ ЧЧ:ММ)")
            return false
        }

        let day = parseInt(clean.substr(0, 2))
        let month = parseInt(clean.substr(2, 2))
        let year = parseInt(clean.substr(4, 4))
        let hours = parseInt(clean.substr(8, 2))
        let minutes = parseInt(clean.substr(10, 2))

        // Проверка валидности
        if (!isValidDate(day, month, year, hours, minutes)) {
            showError("Некорректная дата или время")
            return false
        }

        // Создаем объект Date
        dateValue = new Date(year, month - 1, day, hours, minutes)

        // Формируем строку для storage
        let dateStr = padZero(day) + "/" + padZero(month) + "/" + year + " " + padZero(hours) + ":" + padZero(minutes)

        // Отправляем сигналы
        dateTimeChanged(dateValue)
        dateTimeStringChanged(dateStr)
        dateTimeAccepted(dateStr)

        // Отправляем в storage
        sendToStorage(dateStr)

        // Визуальная обратная связь
        showSuccess()

        console.log("DateTime accepted:", dateStr)
        return true
    }

    // Функция отправки в storage
    function sendToStorage(dateStr) {
        if (!storageObject || !dateStr) return

        try {
            if (typeof storageObject.setDateTimeFromString === 'function') {
                storageObject.setDateTimeFromString(dateStr)
                console.log("DateTime sent to storage:", dateStr)
            } else if (typeof storageObject.setDateTime === 'function') {
                storageObject.setDateTime(dateStr)
                console.log("DateTime sent to storage:", dateStr)
            } else if (typeof storageObject.setDate === 'function' &&
                       typeof storageObject.setTime === 'function') {
                let parts = dateStr.split(" ")
                if (parts.length === 2) {
                    storageObject.setDate(parts[0])
                    storageObject.setTime(parts[1])
                    console.log("DateTime sent to storage:", parts[0], parts[1])
                }
            } else {
                console.warn("No suitable method found in storageObject")
            }
        } catch (error) {
            console.error("Error sending datetime to storage:", error)
        }
    }

    // Визуальная индикация успеха
    function showSuccess() {
        successIndicator.opacity = 1
        successTimer.restart()
    }

    // Визуальная индикация ошибки
    function showError(message) {
        errorTooltip.text = message
        errorTooltip.visible = true
        errorTimer.restart()

        // Встряхиваем поле
        shakeAnimation.start()

        console.warn(message)
    }

    // Анимация ошибки
    SequentialAnimation {
        id: shakeAnimation
        PropertyAnimation { target: dateTimeInput; property: "x"; to: dateTimeInput.x + 10; duration: 50 }
        PropertyAnimation { target: dateTimeInput; property: "x"; to: dateTimeInput.x - 10; duration: 50 }
        PropertyAnimation { target: dateTimeInput; property: "x"; to: dateTimeInput.x + 5; duration: 50 }
        PropertyAnimation { target: dateTimeInput; property: "x"; to: dateTimeInput.x - 5; duration: 50 }
        PropertyAnimation { target: dateTimeInput; property: "x"; to: dateTimeInput.x; duration: 50 }
    }

    // Индикатор успешного ввода
    Rectangle {
        id: successIndicator
        anchors.fill: parent
        color: AppTheme.successFlash
        opacity: 0
        radius: parent.background.radius

        Behavior on opacity {
            NumberAnimation { duration: 200 }
        }
    }

    // Таймер для скрытия индикатора успеха
    Timer {
        id: successTimer
        interval: 500
        onTriggered: successIndicator.opacity = 0
    }

    // Тултип для ошибок
    ToolTip {
        id: errorTooltip
        visible: false
        delay: 0
        timeout: 2000
        x: parent.x
        y: parent.y - height - 5
    }

    Timer {
        id: errorTimer
        interval: 2000
        onTriggered: errorTooltip.visible = false
    }

    // Функция применения маски (только форматирование)
    function applyMask(input) {
        let digits = input.replace(/\D/g, '')
        let result = ""
        let digitIndex = 0

        for (let i = 0; i < mask.length && digitIndex < digits.length; i++) {
            if (mask[i] === '#') {
                result += digits[digitIndex]
                digitIndex++
            } else {
                result += mask[i]
            }
        }

        return result
    }

    // Функция очистки маски
    function internalStripMask(text) {
        return text.replace(/\D/g, '')
    }

    // Поиск следующей цифровой позиции
    function findNextDigit(pos) {
        for (let i = pos; i < mask.length; i++) {
            if (mask[i] === '#') return i
        }
        return mask.length - 1
    }

    // Поиск предыдущей цифровой позиции
    function findPreviousDigit(pos) {
        for (let i = pos; i >= 0; i--) {
            if (mask[i] === '#') return i
        }
        return 0
    }

    // Проверка валидности даты
    function isValidDate(day, month, year, hours, minutes) {
        if (year < 1900 || year > 2100) return false
        if (month < 1 || month > 12) return false
        if (day < 1 || day > 31) return false
        if (hours < 0 || hours > 23) return false
        if (minutes < 0 || minutes > 59) return false

        let testDate = new Date(year, month - 1, day)
        return testDate.getFullYear() === year &&
               testDate.getMonth() === month - 1 &&
               testDate.getDate() === day
    }

    // Форматирование даты в строку для storage (DD/MM/YYYY HH:MM)
    function formatForStorage() {
        if (!dateValue || isNaN(dateValue.getTime())) {
            return ""
        }

        let day = padZero(dateValue.getDate())
        let month = padZero(dateValue.getMonth() + 1)
        let year = dateValue.getFullYear()
        let hours = padZero(dateValue.getHours())
        let minutes = padZero(dateValue.getMinutes())

        return `${day}/${month}/${year} ${hours}:${minutes}`
    }

    // Форматирование текущей строки даты
    function formatDateTimeString() {
        return formatForStorage()
    }

    // Установка даты программно
    function setDate(date) {
        if (!date || isNaN(date.getTime())) {
            console.warn("Invalid date for setDate")
            return
        }

        let formatted = ""
        formatted += padZero(date.getDate()) + "."
        formatted += padZero(date.getMonth() + 1) + "."
        formatted += date.getFullYear() + " "
        formatted += padZero(date.getHours()) + ":"
        formatted += padZero(date.getMinutes())
        text = formatted
    }

    // Установка даты из строки
    function setDateFromString(dateStr) {
        if (!dateStr) return

        let cleanStr = dateStr.replace(/\./g, '/')
        let parts = cleanStr.split(" ")

        if (parts.length >= 2) {
            let dateParts = parts[0].split("/")
            let timeParts = parts[1].split(":")

            if (dateParts.length >= 3 && timeParts.length >= 2) {
                let formatted = ""
                formatted += padZero(parseInt(dateParts[0])) + "."
                formatted += padZero(parseInt(dateParts[1])) + "."
                formatted += dateParts[2] + " "
                formatted += padZero(parseInt(timeParts[0])) + ":"
                formatted += padZero(parseInt(timeParts[1]))
                text = formatted

                // Автоматически подтверждаем при программной установке
                validateAndSubmit()
            }
        }
    }

    // Очистка поля
    function clear() {
        text = ""
        dateValue = new Date()
        dateTimeStringChanged("")
    }

    // Вспомогательная функция для добавления нулей
    function padZero(num) {
        return num < 10 ? "0" + num : num.toString()
    }

    // Стилизация
    background: Rectangle {
        implicitWidth: 200
        implicitHeight: 36
        radius: 8
        color: dateTimeInput.activeFocus ? AppTheme.accentSoft : AppTheme.surface
        border.color: dateTimeInput.activeFocus ? AppTheme.accent : AppTheme.mutedGray
        border.width: dateTimeInput.activeFocus ? 2 : 1

        Behavior on border.color {
            ColorAnimation { duration: 150 }
        }

        Behavior on color {
            ColorAnimation { duration: 150 }
        }
    }

    // Иконка календаря справа
    Item {
        anchors {
            right: parent.right
            rightMargin: 8
            verticalCenter: parent.verticalCenter
        }
        width: 16
        height: 16

        Text {
            anchors.centerIn: parent
            text: "📅"
            font.pixelSize: 12
            opacity: 0.5
        }

        // Клик по иконке тоже подтверждает ввод
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: dateTimeInput.validateAndSubmit()
        }
    }
}