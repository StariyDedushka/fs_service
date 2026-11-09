// devicestatus.h
#ifndef DEVICESTATUS_H
#define DEVICESTATUS_H

#include <QObject>
#include <QtQml/QtQml>
#include <QMap>
#include <QDateTime>
#include "data_structures.h"
#include "serialmanager.h"

/**
 * @brief The DeviceStatus class caches "current device" identity, state, and
 * parameters (read values + staged-but-unsent edits) for QML to bind to.
 *
 * Split out of SerialProtocolDispatcher, which was accumulating this alongside its
 * actual job (protocol/connection lifecycle) and trending back toward a
 * UnifiedInfoStorage-shaped god object. This class does exactly one thing: hold the
 * device-parameter read model + edit buffer. It has no protocol-switching or
 * connection-retry logic — that stays on SerialProtocolDispatcher.
 *
 * Populated by two independent sources, both safe by construction:
 *  - SerialManager's read-finished signals, connected to directly (auto-queued from
 *    the worker thread, same pattern as everywhere else in this app).
 *  - SerialProtocolDispatcher's already-debounced, main-thread lifecycle signals
 *    (deviceFound/disconnected/failedToConnect) for connected/modelDevice/reset —
 *    an ordinary same-thread connection, and a one-way dependency: the dispatcher has
 *    no knowledge this class exists.
 *
 * @see SerialProtocolDispatcher
 */
class DeviceStatus : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    // True once the data Journals/Charts need has actually been freshly received in
    // the *current* connection session -- deliberately distinct from `connected`
    // (device present but not yet downloaded from). Reset on disconnect/failedToConnect
    // via resetDeviceStatus(), same as every other cached field here, so a reconnect
    // always starts this back at false until a fresh download completes. See
    // docs/claude/device-session.md.
    Q_PROPERTY(bool dataReady READ dataReady NOTIFY dataReadyChanged)
    Q_PROPERTY(QString sn READ sn NOTIFY snChanged)
    Q_PROPERTY(QString fwVersion READ fwVersion NOTIFY fwVersionChanged)
    Q_PROPERTY(QString modelDevice READ modelDevice NOTIFY modelDeviceChanged)
    Q_PROPERTY(Device::DeviceState deviceState READ deviceState NOTIFY deviceStateChanged)
    Q_PROPERTY(QDateTime dateTime READ dateTime WRITE setDateTime NOTIFY dateTimeChanged)
    // Distinct from dateTime above, which doubles as the staged, not-yet-written edit
    // buffer for the DevicePage date/time input (so it changes the moment the user
    // starts editing or clicks "set to computer's time", before anything is actually
    // written to the device). This one only ever reflects what the device itself last
    // reported -- for display-only consumers (DisplayScreen's live clock, DevicePage's
    // own read-only "Время" field) that should never jump to an unsaved local edit.
    Q_PROPERTY(QDateTime deviceDateTime READ deviceDateTime NOTIFY deviceDateTimeChanged)
    Q_PROPERTY(uint timezoneShift READ timezoneShift NOTIFY timezoneShiftChanged)
    Q_PROPERTY(int measureInterval READ measureInterval WRITE setMeasureInterval NOTIFY measureIntervalChanged)
    Q_PROPERTY(int startDelay READ startDelay WRITE setStartDelay NOTIFY startDelayChanged)
    // Read-only factory verification (поверка) date, read from the device -- the user
    // never edits or writes it (customer decision: it is factory calibration data).
    // nextVerificationDate is that date + 2 years, exactly what the reference tool
    // prints as "Следующая поверка" and what reports now show.
    Q_PROPERTY(QDate verificationDate READ verificationDate NOTIFY verificationDateChanged)
    Q_PROPERTY(QString verificationDateString READ verificationDateString NOTIFY verificationDateChanged)
    Q_PROPERTY(QString nextVerificationDate READ nextVerificationDate NOTIFY verificationDateChanged)

    QML_ELEMENT
    QML_SINGLETON

public:
    // Ownership is in ApplicationContext, same lifetime/threading rules as
    // SerialProtocolDispatcher (this object lives on the main thread; m_manager lives
    // on the worker thread and is only ever reached via QMetaObject::invokeMethod).
    explicit DeviceStatus(SerialManager *manager,
                          class SerialProtocolDispatcher *dispatcher,
                          QObject *parent = nullptr);
    ~DeviceStatus() = default;

    bool isConnected() const { return m_connected; }
    bool dataReady() const { return m_dataReady; }
    QString sn() const { return m_sn; }
    QString fwVersion() const { return m_fwVersion; }
    QString modelDevice() const { return m_modelDevice; }
    Device::DeviceState deviceState() const { return m_deviceState; }
    QDateTime dateTime() const { return m_dateTime; }
    QDateTime deviceDateTime() const { return m_deviceDateTime; }
    uint timezoneShift() const { return m_timezoneShift; }
    int measureInterval() const { return m_measureInterval; }
    int startDelay() const { return m_startDelay; }
    QDate verificationDate() const { return m_verificationDate; }
    QString verificationDateString() const
    {
        return m_verificationDate.isValid() ? m_verificationDate.toString("dd.MM.yyyy") : QString();
    }
    QString nextVerificationDate() const
    {
        return m_verificationDate.isValid()
                   ? m_verificationDate.addYears(2).toString("dd.MM.yyyy")
                   : QString();
    }
    void setDateTime(const QDateTime &dt);
    void setMeasureInterval(int minutes);
    void setStartDelay(int minutes);
    // Parses "DD/MM/YYYY HH:MM" (DateTimeInput's format) into the staged dateTime edit.
    Q_INVOKABLE void setDateTimeFromString(const QString &dateTime);
    Q_INVOKABLE void setDateTimeNow();
    // Stages "now" AND writes just the date/time to the device (no ranges/interval,
    // no settings verification) -- the "Установить дату и время компьютера" button
    // used to only stage the value and look like it did nothing (complaint R7).
    Q_INVOKABLE void applyDateTimeNow();
    // SD-only sessions never fire onDeviceFound() (SDManager is deliberately independent
    // of any live connection), so the PDF report would otherwise show a blank device
    // model. Called by ApplicationContext with the model type the user already picked in
    // SDCardPage.qml. No-ops while a device is actually connected, so it can never
    // clobber real (live) device identity with an SD read for a different model.
    Q_INVOKABLE void setModelFromSdRead(const QString &modelType);
    // SD blocks carry the full identity in their header, so an SD-only session can now
    // show the real model, serial number and factory calibration date in reports
    // (previously every SD report was labelled 102 with no serial/date at all).
    void setIdentityFromSdRead(const QString &modelType, const QString &serial,
                               const QDate &verificationDate, bool force = false);

    Q_INVOKABLE int getControlRangeLower(Sensors::ReadingType type) const;
    Q_INVOKABLE int getControlRangeUpper(Sensors::ReadingType type) const;
    Q_INVOKABLE void setControlRangeLower(Sensors::ReadingType type, int limit);
    Q_INVOKABLE void setControlRangeUpper(Sensors::ReadingType type, int limit);
    Q_INVOKABLE void setControlRange(Sensors::ReadingType type, int min, int max);

    Q_INVOKABLE float getMeasurement(Sensors::ReadingType type) const;
    Q_INVOKABLE bool checkForViolation() const;
    Q_INVOKABLE uint8_t getControlFlags() const { return m_controlFlags; }

    /**
     * @brief applies the currently-staged dateTime/control-ranges/measureInterval/
     * startDelay (edited via this object's own properties/invokables from QML) to the
     * device. Values are captured by value here (main thread) and handed to the
     * worker thread via the same queued-invoke pattern every other write in this app
     * uses, so there is no cross-thread read of a live object from the worker side.
     */
    Q_INVOKABLE void applyDeviceSettings();
    /**
     * @brief records an inspection at the device's own current time. The device
     * protocol has no "set inspection date to X" command (buildWriteInspectionCommand
     * encodes no date payload — see data-integrity.md) — this is the only inspection
     * write capability that actually exists.
     */
    Q_INVOKABLE void writeInspectionDate();

    // Single source of truth for turning the internal model code ("102"/"212"/"si3k")
    // into the full Russian product name shown to the user ("ТМФЦ-102"/"ТМФЦ-212"/
    // "СИ-3К") -- static (not tied to this object's own current modelDevice) so QML
    // can also use it for a just-detected type that hasn't necessarily been latched
    // into modelDevice yet (e.g. WizardStepConnect.qml's onDeviceFound(type)).
    // Unknown codes are returned unchanged, matching the old ad-hoc per-page fallback
    // behavior rather than showing something clearly broken.
    Q_INVOKABLE static QString modelDisplayName(const QString &modelCode);

signals:
    void connectedChanged(bool connected);
    void dataReadyChanged(bool ready);
    void snChanged(const QString &sn);
    void fwVersionChanged(const QString &version);
    void modelDeviceChanged(const QString &model);
    void deviceStateChanged();
    void dateTimeChanged();
    void deviceDateTimeChanged();
    void timezoneShiftChanged();
    void measureIntervalChanged();
    void startDelayChanged();
    void verificationDateChanged();
    void controlRangesChanged(Sensors::ReadingType type, int min, int max);
    void measurementChanged();
    // Bare progress pings — no payload beyond "this just happened" — for UI progress
    // display (e.g. MainPage.qml's download popup) that wants to know a specific read/
    // write step completed without caring about the value itself.
    void allControlRangesRead();
    void settingsWriteFinished(bool success, const QStringList &failedFields);

private slots:
    void onDeviceFound(const QString &deviceType);
    void onLogsReadFinished();
    void resetDeviceStatus();

private:
    void connectManagerSignals();

    SerialManager *m_manager = nullptr;

    bool m_connected = false;
    bool m_dataReady = false;
    QString m_sn;
    QString m_fwVersion;
    QString m_modelDevice;
    Device::DeviceState m_deviceState = Device::NOP;
    QDateTime m_dateTime;
    QDateTime m_deviceDateTime;
    uint m_timezoneShift = 0;
    int m_measureInterval = 1;
    int m_startDelay = 15;
    QDate m_verificationDate;
    QMap<Sensors::ReadingType, std::pair<int, int>> m_currentRanges;
    uint8_t m_controlFlags = 0;
    float m_inTemp = 0;
    float m_outTemp = 0;
    uint8_t m_inHumid = 0;
    uint8_t m_outHumid = 0;
};

#endif // DEVICESTATUS_H
