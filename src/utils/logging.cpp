#include "logging.h"
#include <QStandardPaths>
#include <QDateTime>

std::shared_ptr<spdlog::logger> Logger::logger = nullptr;

// Default log file name, kept as "logs.txt" for the GUI -- existing installs, support
// instructions and the packaging docs all refer to it by that name. Only a process
// that explicitly asks for a different name (the daemon) deviates from it.
QString Logger::s_logFileName = QStringLiteral("logs.txt");

void Logger::setLogFile(const QString &fileName) {
    // Must run before the sink is opened: spdlog has no way to rename an open file,
    // so a late call is a programming error rather than something to silently apply.
    if (logger) {
        qWarning() << "Logger: setLogFile() ignored, the log file is already open:" << fileName;
        return;
    }
    if (fileName.isEmpty()) {
        qWarning() << "Logger: setLogFile() ignored, empty file name";
        return;
    }
    s_logFileName = fileName;
}

std::shared_ptr<spdlog::logger> Logger::getLogger() {
    // Only ever attempt real initialization once -- if it failed (directory
    // couldn't be created, or the file sink itself couldn't be opened), fall back to
    // qDebug-only logging for the rest of the run rather than retrying (and
    // re-warning) on every single log call.
    static bool initFailed = false;
    if (!logger && !initFailed) {
#ifdef Q_OS_WIN
        // <application root>/logs -- safe here: Windows installs land under
        // {localappdata}\Programs\... (see deploy/windows/fs_service.iss), which is
        // user-writable, so this is genuinely the app's own root directory.
        QString logDirPath = QCoreApplication::applicationDirPath() + "/logs";
#else
        // Deliberately not applicationDirPath() on Linux: installs land under
        // /opt/fs_service (see deploy/linux/fs-service.spec), a shared, root-owned
        // tree not writable by a normal user, and read-only entirely under AppImage.
        // This per-user directory is the practical Linux equivalent of "application
        // root" for a system-package install. See docs/claude/logging.md.
        QString logDirPath = QDir::homePath() + "/.fs_service/logs";
#endif

        QDir dir(logDirPath);
        if (!dir.exists() && !dir.mkpath(".")) {
            qWarning() << "Logger: failed to create log directory, file logging disabled for this run:" << logDirPath;
            initFailed = true;
            return nullptr;
        }

        try {
            // One rotating sink per process, each with its own file: spdlog's rotating
            // sink opens in append mode, but rotation renames the file chain and then
            // reopens the base file with truncate=true. Two processes (GUI + daemon)
            // sharing one file each track their own current_size_, so they rotate each
            // other's log away, interleave half-written lines, and -- on Windows, where
            // a rename can fail while the other process holds the file open -- truncate
            // the shared file out from under the other process. That is what used to
            // erase the GUI's log: the daemon writes ~43 000 scan lines a day into the
            // same logs.txt. See docs/claude/logging.md.
            logger = spdlog::rotating_logger_mt("file_logger",
                                                logDirPath.toStdString() + "/" + s_logFileName.toStdString(),
                                                1 * 1024 * 1024,
                                                3);
            spdlog::set_pattern("[%Y-%m-%d %H:%M:%S] [%l] %v");
            // spdlog's default flush level is "off": entries sit in stdio's buffer and
            // only reach disk when it fills (~4 KiB) or on a clean shutdown. Both
            // executables are routinely killed rather than closed gracefully (the
            // Windows installer runs `taskkill /F /IM appfs_service_daemon.exe`, users
            // use Task Manager, system shutdown doesn't wait for a console-less daemon)
            // -- so the last, often only, session's lines were regularly lost. That is
            // one more way "the app was started but there is no log" happened. Logging
            // volume is a handful of entries per run now that idle scans aren't logged,
            // so flushing each info/warn/error entry (fflush, not fsync) is free.
            logger->flush_on(spdlog::level::info);
        } catch (const spdlog::spdlog_ex &ex) {
            qWarning() << "Logger: failed to open log file, file logging disabled for this run:" << ex.what();
            initFailed = true;
            return nullptr;
        }
    }
    return logger;
}

void Logger::logInfo(const QString &message) {
    if (auto log = getLogger())
        log->info(message.toStdString());
    qDebug() << message;
}

void Logger::logError(const QString &message) {
    if (auto log = getLogger())
        log->error(message.toStdString());
    qDebug() << message;
}

void Logger::logWarning(const QString& message) {
    if (auto log = getLogger())
        log->warn(message.toStdString());
    qDebug() << message;
}

void Logger::startSession(const QString &launchMode) {
    auto log = getLogger();
    if (!log)
        return;

    const QString version = QCoreApplication::applicationVersion();
    const QString startTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

    log->info("==================================================");
    log->info("Application start");
    log->info(("Version: " + version).toStdString());
    log->info(("Start time: " + startTime).toStdString());
    log->info(("Start mode: " + launchMode).toStdString());
    log->info("==================================================");
    log->flush();
}
