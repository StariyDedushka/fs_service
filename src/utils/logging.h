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
  // Selects the log file this process writes to -- a bare file name inside the same
  // platform-conditional log directory used by getLogger(). Defaults to "logs.txt",
  // the GUI's historical name, so the GUI needs no call at all. The daemon calls this
  // once with its own name, before its first log call, so its scan chatter can never
  // rotate/interleave the GUI's log again. See docs/claude/logging.md.
  static void setLogFile(const QString& fileName);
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
 static QString s_logFileName;
};

#endif // LOGGING_H
