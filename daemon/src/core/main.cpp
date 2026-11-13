#include <QCoreApplication>
#include <QCommandLineParser>
#include "../serial/serialprotocoldispatcher.h"
#include "../serial/protocol102.h"
#include "../serial/protocol212.h"
#include "../serial/protocolsi3k.h"
#include "applicationinterface.h"
#include "logging.h"
#include "version.h"



int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    QCoreApplication::setApplicationVersion(APP_VERSION);
    // The daemon and the GUI used to share one logs.txt in the same directory. The
    // daemon's 2-second scan loop writes ~43 000 lines a day (2 s interval, 24/7), which
    // rotated the GUI's log out of existence and interleaved partial lines into it --
    // that is why users had "application launched, but no application log" reports.
    // A separate file (same directory, same rotating-sink policy) ends both problems.
    // Must be called before the first log call, i.e. before startSession() below --
    // see docs/claude/logging.md.
    Logger::setLogFile("daemon_logs.txt");
    // Always "daemon" -- there's no other meaningfully different way this executable
    // itself gets started (unlike the GUI, which can be launched either manually or
    // by this daemon). See docs/claude/logging.md.
    Logger::startSession("daemon");
    Logger::logInfo("Daemon started, version " + QString(APP_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription("This application is a daemon used to launch FS_Service tool suite when a special device is detected on the COM port.");
    parser.addHelpOption();

    QCommandLineOption verbose("verbose", "Run daemon with extended logging");
    parser.addOption(verbose);

    QCommandLineOption noGuiOption("nogui", "Run FS Service in silent mode when a device is detected");
    parser.addOption(noGuiOption);

    // Third constructor arg (valueName) is required for the option to actually take a
    // value at all -- without it, QCommandLineOption defaults to a boolean flag, so
    // "--execpath <path>" would leave <path> as an unconsumed positional argument and
    // parser.value(executablePath) would always come back empty.
    QCommandLineOption executablePath(QStringList() << "execpath", "Full path to the FS_Service executable file", "path");
    parser.addOption(executablePath);

    parser.addPositionalArgument("execpath", "Full path to the FS_service executable file");

    parser.process(a);

    QString execPath;
    if (parser.isSet(executablePath)) {
        execPath = parser.value(executablePath);
    } else if (!parser.positionalArguments().isEmpty()) {
        execPath = parser.positionalArguments().first();
    }
    if(execPath.isEmpty()) {
        qDebug() << "Specify full path to the FS_Service application in the --execpath parameter to launch daemon";
        return -1;
    }

    bool verboseLogging = parser.isSet(verbose);
    bool noGui = parser.isSet(noGuiOption);
    // manager lifeftime is managed by the dispatcher
    SerialProtocolDispatcher dispatcher(new SerialManager(verboseLogging));
    ApplicationInterface interface;

    dispatcher.registerProtocolFactory("102", [&]() {
        auto protocol = std::make_unique<Protocol102>();
        protocol->setParent(dispatcher.manager());  // memory safety fallback -- destroyed when the parent is deleted
        return protocol;
    });
    dispatcher.registerProtocolFactory("212", [&]() {
        auto protocol = std::make_unique<Protocol212>();
        protocol->setParent(dispatcher.manager());
        return protocol;
    });
    dispatcher.registerProtocolFactory("si3k", [&]() {
        auto protocol = std::make_unique<ProtocolSi3k>();
        protocol->setParent(dispatcher.manager());
        return protocol;
    });

    QObject::connect(&dispatcher, &SerialProtocolDispatcher::deviceFound, [&](const QString& device, const QString& port) {
        // deviceFound can fire a second time from the already-in-progress scan while
        // the first hand-off is still being set up. Don't launch/log again.
        if (interface.state() == ApplicationInterface::ServiceProgramState::Running) {
            dispatcher.stopPollTimer();
            return;
        }
        Logger::logInfo(QString("Daemon: device found (%1 on %2), launching service program").arg(device, port));
        if (interface.openApplication(noGui, execPath, device, port)) {
            dispatcher.stopPollTimer();
            Logger::logInfo("Daemon: polling stopped, service program running");
        } else {
            // Keep polling: without this the daemon would stop scanning while no
            // service program exists, and the device would never be retried.
            Logger::logWarning("Daemon: could not launch service program; continuing to poll");
        }
    });
    // Deliberately NOT logged: a scan that finds no device. failedToConnect() fires on
    // every 2-second poll tick while no device is attached (~43 000 lines/day), which
    // is what flooded the log. The start of each scanning session is logged once, in
    // SerialProtocolDispatcher::startPollTimer() instead.
    // The daemon no longer quits once it hands off to fs_service -- it keeps running
    // and resumes polling once the service program closes, so repeated device-found/
    // launch/close cycles work indefinitely instead of only once. See
    // docs/claude/daemon-lifecycle.md.
    QObject::connect(&interface, &ApplicationInterface::serviceProgramClosed, [&]() {
        Logger::logInfo("Daemon: service program closed, resuming polling");
        dispatcher.startPollTimer();
    });

    // "Daemon: scan started" is logged by the dispatcher itself (startPollTimer()),
    // from the one place that actually begins scanning -- on startup and on every
    // resume -- so the two can't drift apart or get logged twice.
    return a.exec();
}
