#include "application/applicationcontext.h"
#include <QDir>
#include <QApplication>
#include <QLockFile>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QIcon>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtWebEngineQuick/QtWebEngineQuick>
#include "logging.h"
#include "version.h"


class Logger;
class ApplicationContext;

Q_IMPORT_QML_PLUGIN(fs_service_UIPlugin)

int main(int argc, char *argv[])
{
  // Single instance, acquired BEFORE QtWebEngineQuick::initialize(): two GUI
  // instances share the default WebEngine profile and the second one aborts inside
  // Qt6WebEngineCore.dll (exception 0x80000003). That is exactly what happened when
  // the daemon launched its own instance while a manually opened one was running:
  // the daemon saw each new process die after ~2 s and relaunched it in a loop, so
  // no window/tables ever stayed open. A second launch now exits cleanly instead.
  QLockFile instanceLock(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                             .filePath("fs_service_single_instance.lock"));
  instanceLock.setStaleLockTime(30000);
  if (!instanceLock.tryLock(200)) {
      qWarning("FS Service is already running; this instance will exit.");
      return 0;
  }

  // Web Engine is used for Canvas.js to render charts in a web browser environment
  QtWebEngineQuick::initialize();
  // Explicit, single cross-platform Quick Controls style — without this, Qt resolves
  // a different native-feeling default per OS, so custom components built against
  // one style's assumptions (e.g. AppCheckBox.qml) could look/behave subtly
  // differently depending on which platform happened to run the app. "Fusion" (not
  // "Basic") specifically: Fusion is what this app already rendered correctly with
  // by default before this line existed (confirmed: this is Qt's own default
  // resolution on Linux when nothing is set) and, unlike "Basic", it already applies
  // sensible light-theme colors to unstyled native controls (TabBar/Popup/ComboBox/
  // Label) that this app doesn't explicitly theme everywhere — switching to "Basic"
  // turned several of those into black-on-black/invisible regressions, since Basic's
  // own defaults assume the app themes every control explicitly, which this one
  // doesn't (yet) do. Fusion gets the "one consistent style on every platform" goal
  // just as well, since it's bundled with every desktop Qt6 install, with none of
  // that regression risk.
  QQuickStyle::setStyle("Fusion");
  QApplication a(argc, argv);
  QApplication::setOrganizationName("fs_corp");
  QApplication::setApplicationName("FS Service");
  QApplication::setApplicationVersion(APP_VERSION);
  // Window/taskbar icon for every window in the app -- QtQuick's Window/
  // ApplicationWindow types have no scriptable `icon` QML property to set this
  // per-window (confirmed at runtime: rejected as "non-existent property"), so this
  // is the actual mechanism, same as any QGuiApplication-based app. resources/
  // icon.png isn't part of the repo by default (see CMakeLists.txt's ICON_FILES) --
  // QIcon(":/resources/icon.png") is silently null if it's absent, which
  // QApplication::setWindowIcon() already handles gracefully (falls back to the
  // platform default), so this is safe to call unconditionally either way. The
  // ":/resources/..." prefix (not ":/icon.png") matches every other asset here --
  // qt_add_resources() derives the qrc path from icon.png's location relative to
  // the repo root, same as save.png/load.png/etc (see SideBar.qml's "qrc:/resources/
  // save.png" for the same pattern) -- confirmed at runtime via QDirIterator(":/",
  // Subdirectories) after ":/icon.png" turned out to silently resolve to nothing.
  QApplication::setWindowIcon(QIcon(":/resources/icon.png"));

  QCommandLineParser parser;
  parser.setApplicationDescription("The application for downloading and parsing data from 102/212/SI-3K TMFC devices.");
  parser.addHelpOption();


  // QCommandLineOption noGuiOption("nogui", "Run program in noGUI mode");
  // parser.addOption(noGuiOption);

  QCommandLineOption reportOption("report", "Run program with only the report function");
  parser.addOption(reportOption);

  // Explicit, not inferred from device/port argument presence -- the daemon passes
  // this directly (ApplicationInterface::openApplication()) when it launches this
  // executable. Kept separate from the "daemonlaunch" bool below, which still
  // legitimately gates silent/report-only startup based on device+port presence --
  // a different concern from what the log header should say. See docs/claude/logging.md.
  QCommandLineOption launchModeOption("launch-mode", "How the application was launched: daemon or manual", "mode", "manual");
  parser.addOption(launchModeOption);

  parser.addPositionalArgument("device", "Launch the application assuming the specified device is already found");
  parser.addPositionalArgument("port", "Port that the found device communicates on");

  parser.process(a);

  Logger::startSession(parser.value(launchModeOption));

  // bool noGuiMode = parser.isSet(noGuiOption);


  QString deviceType;
  QString port;
  if(parser.positionalArguments().count() >= 2) {
    deviceType = parser.positionalArguments().at(0);
    port = parser.positionalArguments().at(1);
  }


  QMap<QString,QString> args;
  args["device"] = deviceType;
  args["port"] = port;

  QMap<QString, bool> options;
  // options["nogui"] = noGuiMode;
  options["daemonlaunch"] = !deviceType.isEmpty() && !port.isEmpty();

  ApplicationContext appContext(nullptr, options);
  QQmlApplicationEngine engine;

  appContext.registerContextToQml(engine, appContext);

  // delay emitting the daemonFoundDevice(name) signal in the ApplicationContext until QML has loaded completely
  // this is needed because the signal is sent immediately after creating ApplicationContext, but before the UI is initialized
  QTimer::singleShot(50, &appContext, [&appContext, args]() {
      appContext.parseArguments(args);
  });

  return a.exec();
}
