#include "applicationinterface.h"
#include "logging.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>
#else
#include <csignal>
#include <cerrno>
#include <QDir>
#include <QFile>
#endif

ApplicationInterface::ApplicationInterface(QObject *parent)
    : QObject(parent)
    , m_watchTimer(new QTimer(this))
{
    m_watchTimer->setInterval(2000);
    connect(m_watchTimer, &QTimer::timeout, this, &ApplicationInterface::checkServiceProgramAlive);
}

bool ApplicationInterface::openApplication(bool noGuiMode, QString appPath, QString deviceName, const QString& port) {
    Q_UNUSED(noGuiMode)
    // If the user already opened the GUI (or a previous launch is still starting),
    // starting a second one makes QtWebEngine abort inside its shared default profile
    // (0x80000003). The daemon then sees the new PID die and launches again -> a
    // crash loop with no window/tables ever staying open. Watch the EXISTING service
    // program instead, without starting another.
    if (isServiceProgramRunning()) {
        Logger::logInfo("Daemon: service program already running, not launching another");
        m_pid = -1;
        m_state = ServiceProgramState::Running;
        emit serviceProgramStarted();
        m_watchTimer->start();
        return true;
    }

    QStringList args;
    args << deviceName << port << "--launch-mode" << "daemon";

    qint64 pid = 0;
    if (!QProcess::startDetached(appPath, args, QString(), &pid)) {
        Logger::logError(QString("Daemon: failed to launch service program: %1").arg(appPath));
        return false;
    }

    m_pid = pid;
    m_state = ServiceProgramState::Running;
    emit serviceProgramStarted();
    m_watchTimer->start();
    return true;
}

void ApplicationInterface::checkServiceProgramAlive()
{
    // m_pid == -1 means "an already-running external GUI is being watched", so the
    // process NAME is polled instead of a single PID.
    const bool alive = (m_pid > 0) ? isProcessRunning(m_pid) : isServiceProgramRunning();
    if (alive)
        return;

    m_watchTimer->stop();
    m_state = ServiceProgramState::NotRunning;
    emit serviceProgramClosed();
}

bool ApplicationInterface::isProcessRunning(qint64 pid)
{
    if (pid <= 0)
        return false;

#ifdef Q_OS_WIN
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!handle)
        return false;
    DWORD exitCode = 0;
    bool running = GetExitCodeProcess(handle, &exitCode) && exitCode == STILL_ACTIVE;
    CloseHandle(handle);
    return running;
#else
    // kill(pid, 0) sends no signal -- it's the POSIX-standard way to check whether a
    // process exists (and is visible to us) without affecting it. ESRCH means "no
    // such process"; any other outcome (0, or EPERM -- exists but owned by another
    // user) means it's still running.
    if (::kill(static_cast<pid_t>(pid), 0) == 0)
        return true;
    return errno != ESRCH;
#endif
}

bool ApplicationInterface::isServiceProgramRunning()
{
#ifdef Q_OS_WIN
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return false;

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            const QString name = QString::fromWCharArray(entry.szExeFile);
            if (name.startsWith(QStringLiteral("fs_service-"), Qt::CaseInsensitive)
                && name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
#else
    const QDir proc(QStringLiteral("/proc"));
    const QStringList pids = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : pids) {
        bool ok = false;
        pid.toInt(&ok);
        if (!ok)
            continue;
        QFile comm(QStringLiteral("/proc/") + pid + QStringLiteral("/comm"));
        if (!comm.open(QIODevice::ReadOnly))
            continue;
        const QString name = QString::fromLatin1(comm.readAll()).trimmed();
        if (name.startsWith(QStringLiteral("fs_service")))
            return true;
    }
    return false;
#endif
}
