// Этот файл только для подсказок в QtCreator
// Не добавляйте его в ресурсы!

// Мета-информация о фабрике
pragma Singleton
import QtQuick 2.15

QtObject {
    readonly property string __meta__: "Это файл только для подсказок"
    
    // Свойства
    property var activeManager: null
    property string activeManagerType: ""
    property var availableManagers: []
    
    // Методы
    function getManager(managerId) { return null }
    function setActiveManager(managerId) { }
    function detectActiveManager() { return null }
    
    // Сигналы
    signal activeManagerChanged()
    signal managerRegistered(string managerId)
}
