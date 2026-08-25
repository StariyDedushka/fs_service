#include "logging.h"
#include <QStandardPaths>
#include <QDateTime>

std::shared_ptr<spdlog::logger> Logger::logger = nullptr;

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
            logger = spdlog::rotating_logger_mt("file_logger",
                                                logDirPath.toStdString() + "/logs.txt",
                                                1 * 1024 * 1024,
                                                3);
            spdlog::set_pattern("[%Y-%m-%d %H:%M:%S] [%l] %v");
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
