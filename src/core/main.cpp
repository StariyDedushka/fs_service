#include "application/applicationcontext.h"
#include <QDir>
#include <QApplication>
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
