#include "applicationinterface.h"

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <csignal>
#include <cerrno>
#endif

ApplicationInterface::ApplicationInterface(QObject *parent)
    : QObject(parent)
    , m_watchTimer(new QTimer(this))
{
    m_watchTimer->setInterval(2000);
    connect(m_watchTimer, &QTimer::timeout, this, &ApplicationInterface::checkServiceProgramAlive);
}

void ApplicationInterface::openApplication(bool noGuiMode, QString appPath, QString deviceName, const QString& port) {
    // fs_service has no --daemon/--nogui option to receive (that block is commented
    // out in its main.cpp) — it already infers silent-launch mode on its own, purely
    // from being started with device+port positional args (see ApplicationContext::
    // parseArguments's "daemonlaunch" handling), gated by its own persisted
    // Settings::daemonLaunchGui() toggle. Passing an extra flag it doesn't recognize
    // made QCommandLineParser::process() reject it outright and exit immediately —
    // the exact opposite of a silent launch. noGuiMode is kept as a parameter (in
    // case a real opt-in flag is added to fs_service later) but currently unused.
    Q_UNUSED(noGuiMode)
    QStringList args;
    args << deviceName << port << "--launch-mode" << "daemon";

    qint64 pid = 0;
    if (!QProcess::startDetached(appPath, args, QString(), &pid)) {
        return;
    }

    m_pid = pid;
    m_state = ServiceProgramState::Running;
    emit serviceProgramStarted();
    m_watchTimer->start();
}

void ApplicationInterface::checkServiceProgramAlive()
{
    if (isProcessRunning(m_pid))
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
