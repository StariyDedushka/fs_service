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
        Logger::logInfo(QString("Daemon: device found (%1 on %2), launching service program").arg(device, port));
        interface.openApplication(noGui, execPath, device, port);
        dispatcher.stopPollTimer();
        Logger::logInfo("Daemon: polling stopped, service program running");
    });
    QObject::connect(&dispatcher, &SerialProtocolDispatcher::failedToConnect, [&]() {
        Logger::logWarning("Daemon: scan finished, no device found");
    });
    // The daemon no longer quits once it hands off to fs_service -- it keeps running
    // and resumes polling once the service program closes, so repeated device-found/
    // launch/close cycles work indefinitely instead of only once. See
    // docs/claude/daemon-lifecycle.md.
    QObject::connect(&interface, &ApplicationInterface::serviceProgramClosed, [&]() {
        Logger::logInfo("Daemon: service program closed, resuming polling");
        dispatcher.startPollTimer();
    });

    Logger::logInfo("Daemon: polling started");
    return a.exec();
}
