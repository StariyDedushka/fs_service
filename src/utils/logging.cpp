#include "logging.h"


// Инициализация статического члена класса
std::shared_ptr<spdlog::logger> Logger::logger = nullptr;

std::shared_ptr<spdlog::logger> Logger::getLogger() {
    if (!logger) {

        QString logDirPath = QCoreApplication::applicationDirPath() + "/logs";

        QDir dir(logDirPath);
        if (!dir.exists()) {
            if (!dir.mkpath(".")) {
                qDebug() << "Не удалось создать директорию для логирования!";
                throw std::runtime_error("Failed to create log directory");
            }
        }


        logger = spdlog::rotating_logger_mt("file_logger", logDirPath.toStdString() + "/logs.txt", 1 * 1024 * 1024, 3);

        spdlog::set_pattern("[%Y-%m-%d %H:%M:%S] [%l] %v");
    }
    return logger;
}

void Logger::logInfo(const std::string &message) {
    getLogger()->info(message);
    qDebug() << QString::fromStdString(message);
}

void Logger::logError(const std::string &message) {
    getLogger()->error(message);
    qDebug() << QString::fromStdString(message);
}

void Logger::logWarning(const std::string &message) {
    getLogger()->warn(message);
    qDebug() << QString::fromStdString(message);
}
