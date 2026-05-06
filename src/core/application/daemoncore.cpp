#include "daemoncore.h"

DaemonCore::DaemonCore(SerialProtocolDispatcher *factory, QObject *parent)
    : QObject(parent)
    , factory(factory)
{
    // Коннекты один раз — оба менеджера сигнализируют в одни слоты
    // connect(factory->manager("si3k"), &AbstractSerialManager::deviceFound,        this, &DaemonCore::deviceConnected);
    // connect(factory->manager("si3k"), &AbstractSerialManager::deviceDisconnected, this, &DaemonCore::deviceDisconnected);
    // connect(factory->manager("102"),  &AbstractSerialManager::deviceFound,        this, &DaemonCore::deviceConnected);
    // connect(factory->manager("102"),  &AbstractSerialManager::deviceDisconnected, this, &DaemonCore::deviceDisconnected);

    // activeManagerChanged намеренно НЕ подключаем к scanForDevices — это создаёт петлю
    scanTimer.setInterval(10000);
    connect(&scanTimer, &QTimer::timeout, this, &DaemonCore::scanForDevices);
    scanTimer.start();
}

void DaemonCore::scanForDevices() {
    if (connected) return;
    // factory->getManager("si3k")->auto_search_com_ports();
    // factory->getManager("102")->auto_search_com_ports();
}

void DaemonCore::deviceConnected(const QString& device) {
    connected = true;
    scanTimer.stop(); // нет смысла продолжать скан после нахождения устройства

    // Определяем какой менеджер нашёл устройство и выставляем активным
    // if (sender() == factory->getManager("si3k"))
    //     factory->setActiveManager("si3k");
    // else if (sender() == factory->getManager("102"))
    //     factory->setActiveManager("102");
}

void DaemonCore::deviceDisconnected(const QString& device) {
    connected = false;
    scanTimer.start(); // возобновляем скан после отключения
}
