// serialmanagerdispatcher.h
#ifndef SERIALMANAGERDISPATCHER_H
#define SERIALMANAGERDISPATCHER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QMap>
#include <QStringList>
#include <functional>
#include <memory>
#include "data_structures.h"
#include "abstractserialprotocol.h"
#include "serialmanager.h"

class UnifiedInfoStorage;

class SerialManagerDispatcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableProtocols READ availableProtocols NOTIFY availableProtocolsChanged)
    Q_PROPERTY(QString activeProtocol READ activeProtocol NOTIFY activeProtocolChanged)
    Q_PROPERTY(SerialManager* manager READ manager CONSTANT)
    QML_ELEMENT
    QML_SINGLETON

public:
    // Менеджер создаётся и владеется в ApplicationContext,
    // диспетчер получает только указатель
    explicit SerialManagerDispatcher(SerialManager *manager,
                                     UnifiedInfoStorage *storage,
                                     QObject *parent = nullptr);
    ~SerialManagerDispatcher() = default;

    QStringList availableProtocols() const { return m_protocolTypes; }
    QString activeProtocol() const { return m_activeProtocol; }
    SerialManager *manager() const { return m_manager; }

    void registerProtocolFactory(const QString &protocolType,
                                 std::function<std::unique_ptr<AbstractSerialProtocol>()> factory);

public slots:
    void setActiveProtocol(const QString &protocolType);
    void searchWithAllProtocols();
    void connectToDevice();
    void closeActivePort();
    void downloadData();

signals:
    void availableProtocolsChanged();
    void activeProtocolChanged(const QString &protocolType);
    void deviceFound(const QString &protocolType);
    void failedToConnect();
    void connected();

    // Прокси-сигналы от менеджера
    void controlRangeReadFinished(const QString &field, int min, int max);
    void serialNumberReadFinished(const QString &serialNumber);
    void firmwareVersionReadFinished(const QString &version);
    void logDataReady(const QVector<Data::LogPoint> &data);
    void logsReadFinished();
    void timezoneReadFinished();
    void inspectionsReadFinished();
    void startDelayReadFinished();
    void intervalReadFinished();

private slots:
    void onDeviceFound(const QString &deviceType);
    void onConnected();
    void onFailedToConnect();

private:
    void searchNextProtocol();
    void connectManagerSignals();
    std::unique_ptr<AbstractSerialProtocol> createProtocol(const QString &type);

    // Не владеем — владелец ApplicationContext
    SerialManager *m_manager = nullptr;
    UnifiedInfoStorage *m_storage = nullptr;

    QMap<QString, std::function<std::unique_ptr<AbstractSerialProtocol>()>> m_protocolFactories;
    QStringList m_protocolTypes;

    QString m_activeProtocol;
    QStringList m_pendingProtocols;
    bool m_isSearching = false;
};

#endif // SERIALMANAGERDISPATCHER_H