#ifndef APPLICATIONINTERFACE_H
#define APPLICATIONINTERFACE_H

#include <QObject>
#include <QProcess>
#include <QTimer>

// Launches the GUI ("service program") and tracks whether it's still running, so the
// daemon knows when to resume serial-port polling. Deliberately does NOT hold a
// QProcess handle to the launched GUI -- QProcess::start() would tie the GUI's
// lifetime to this object's (Qt kills a still-running child if its QProcess wrapper
// is destroyed while running), which would make the GUI die if the daemon itself is
// ever killed/restarted. Launches fully detached (QProcess::startDetached(), as
// before) and instead polls the GUI's PID for liveness on a lightweight timer -- the
// GUI stays completely independent of the daemon's own process lifetime, same as
// today. See docs/claude/daemon-lifecycle.md.
class ApplicationInterface : public QObject
{
    Q_OBJECT
public:
    enum class ServiceProgramState { NotRunning, Running };

    explicit ApplicationInterface(QObject *parent = nullptr);
    void openApplication(bool noGuiMode, QString appPath, QString deviceName, const QString& port);
    ServiceProgramState state() const { return m_state; }

signals:
    void serviceProgramStarted();
    void serviceProgramClosed();

private slots:
    void checkServiceProgramAlive();

private:
    // Platform-specific existence check for a PID -- the only place the Windows/
    // Linux difference lives; everything else in this class and in main.cpp stays
    // platform-agnostic.
    static bool isProcessRunning(qint64 pid);

    qint64 m_pid = 0;
    QTimer *m_watchTimer = nullptr;
    ServiceProgramState m_state = ServiceProgramState::NotRunning;
};

#endif // APPLICATIONINTERFACE_H
