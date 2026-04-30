#include "logging.h"
#include <QStandardPaths>

std::shared_ptr<spdlog::logger> Logger::logger = nullptr;

std::shared_ptr<spdlog::logger> Logger::getLogger() {
    if (!logger) {
        // Используем домашнюю директорию пользователя вместо applicationDirPath
        // потому что AppImage монтируется в read-only
        QString logDirPath = QDir::homePath() + "/.fs_service/logs";

        // Альтернативный вариант через QStandardPaths (рекомендовано)
        // QString logDirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logs";

        QDir dir(logDirPath);
        if (!dir.exists()) {
            if (!dir.mkpath(".")) {
                qDebug() << "Не удалось создать директорию для логирования: " << logDirPath;
                throw std::runtime_error("Failed to create log directory");
            }
        }

        logger = spdlog::rotating_logger_mt("file_logger",
                                            logDirPath.toStdString() + "/logs.txt",
                                            1 * 1024 * 1024,
                                            3);

        spdlog::set_pattern("[%Y-%m-%d %H:%M:%S] [%l] %v");
    }
    return logger;
}

void Logger::logInfo(const QString &message) {
    getLogger()->info(message.toStdString());
    qDebug() << message;
}

void Logger::logError(const QString &message) {
    getLogger()->error(message.toStdString());
    qDebug() << message;
}

void Logger::logWarning(const QString& message) {
    getLogger()->warn(message.toStdString());
    qDebug() << message;
}