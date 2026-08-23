// serialtransport.h
#ifndef SERIALTRANSPORT_H
#define SERIALTRANSPORT_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <functional>

// Owns the QSerialPort and every raw byte-level I/O primitive: opening/closing a named
// port, writing bytes, accumulating a response with timeouts, baud-rate switching.
// No protocol knowledge (command bytes, checksums, parsing) and no application/storage
// knowledge — a pure transport. Lives on the same worker thread SerialDeviceWorker
// lives on (moved there by ApplicationContext, unchanged from before this split).
class SerialTransport : public QObject
{
    Q_OBJECT

public:
    explicit SerialTransport(QObject *parent = nullptr);
    ~SerialTransport() override;

    void initPort();

    bool open();
    bool openNamed(const QString &portName);
    void close();
    bool isOpen() const;

    QString portName() const;
    void setPortName(const QString &name);
    uint8_t portNumber() const;

    void setBaudRate(qint32 baud);
    void clear(QSerialPort::Directions dirs = QSerialPort::AllDirections);
    void flush();

    // errorCheck (optional): invoked once per received chunk while accumulating the
    // response — mirrors the original per-chunk protocol::parseForError() diagnostic
    // that used to live inline here, kept as an injected callback so this class never
    // needs to know about AbstractSerialProtocol.
    QByteArray requestData(const QByteArray &commands,
                            int interPacketTimeoutMs = 50,
                            int globalTimeoutMs = 500,
                            const std::function<bool(const QByteArray&)> &errorCheck = {});
    void sendCommands(const QByteArray &commands);
    static QList<QByteArray> splitCommands(const QByteArray &commands);

signals:
    void opened();
    void closed();
    void errorOccurred(QSerialPort::SerialPortError error);

private slots:
    void onPortError(QSerialPort::SerialPortError error);

private:
    QSerialPort *m_serialPort = nullptr;

    // Writes a wake burst before an F0 EA E5-prefixed frame, then the frame itself.
    // See serialtransport.cpp for why.
    qint64 writeFrame(const QByteArray &frame);
};

#endif // SERIALTRANSPORT_H
