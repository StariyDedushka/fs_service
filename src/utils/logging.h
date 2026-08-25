#ifndef LOGGING_H
#define LOGGING_H

#include <QDir>
// #include <QMessageBox>
#include <QCoreApplication>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/rotating_file_sink.h>

class Logger
{
public:
  static void logInfo(const QString& message);
  static void logError(const QString& message);
  static void logWarning(const QString& message);
  // Writes a fixed-format startup header block (version, start time, launch mode) to
  // the log file -- call once, early in main(), before any other Logger::log* call.
  // launchMode is a free-form string ("manual"/"daemon" for the GUI, always "daemon"
  // for the daemon executable itself). See docs/claude/logging.md.
  static void startSession(const QString &launchMode);

private:
 static std::shared_ptr<spdlog::logger> getLogger();
 static std::shared_ptr<spdlog::logger> logger;
};

#endif // LOGGING_H
