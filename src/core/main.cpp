#include "application/applicationcontext.h"
#include <QDir>
#include <QApplication>
#include <QQuickStyle>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtWebEngineQuick/QtWebEngineQuick>
#include "logging.h"


class Logger;
class ApplicationContext;

Q_IMPORT_QML_PLUGIN(fs_service_UIPlugin)

int main(int argc, char *argv[])
{
  QDir dir("logs");
  dir.mkpath(".");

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

  QCommandLineParser parser;
  parser.setApplicationDescription("The application for downloading and parsing data from 102/212/SI-3K TMFC devices.");
  parser.addHelpOption();


  // QCommandLineOption noGuiOption("nogui", "Run program in noGUI mode");
  // parser.addOption(noGuiOption);

  QCommandLineOption reportOption("report", "Run program with only the report function");
  parser.addOption(reportOption);

  parser.addPositionalArgument("device", "Launch the application assuming the specified device is already found");
  parser.addPositionalArgument("port", "Port that the found device communicates on");

  parser.process(a);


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
