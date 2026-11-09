// serialmanager.h
#ifndef SERIALMANAGER_H
#define SERIALMANAGER_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <QElapsedTimer>
#include <QDeadlineTimer>
#include "abstractserialprotocol.h"
#include <QtDebug>

class SerialManager : public QObject
{
    Q_OBJECT

public:
    explicit SerialManager(bool verbose = false, QObject *parent = nullptr);
    ~SerialManager() override;

    void setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol);
    AbstractSerialProtocol* protocol() const { return m_protocol.get(); }
    QString type() const;
    void clear() { m_serialPort->clear(); }
    void flush() { m_serialPort->flush(); }

    void initComPort();
    bool autoSearchComPorts();
    void closeSerialPort();
    bool isConnected() const { return m_serialPort && m_serialPort->isOpen(); }

    QByteArray requestData(const QByteArray &command,
                           int interPacketTimeoutMs = 50,
                           int globalTimeoutMs = 500);
    QList<QByteArray> splitCommands(const QByteArray& commands);
    void sendCommands(const QByteArray &commands);
    // bool tryRecoverFromSpeedConflict();

public slots:


signals:
    void disconnected();
    void failedToConnect();
    void deviceFound(const QString &device, const QString& port);
    void deviceDisconnected(const QString &type);

private slots:
    // void setupPollTimer();
    // void stopPollTimer();
    void handlePortError(QSerialPort::SerialPortError error);


private:
    // bool pollPorts();
    bool identifyDevice();
    void resetSpeed();
    void setHighBaudRate();
    // Writes a wake burst before an F0 EA E5-prefixed frame, then the frame itself.
    // See serialmanager.cpp for why.
    qint64 writeFrame(const QByteArray &frame);

    QSerialPort *m_serialPort = nullptr;

    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    // QTimer *m_pollTimer = nullptr;
    bool m_verbose = false;
};

#endif // SERIALMANAGER_H