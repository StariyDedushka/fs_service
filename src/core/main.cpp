#include "application/applicationcontext.h"
#include <QDir>
#include <QApplication>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtWebEngineQuick/QtWebEngineQuick>
#include "logging.h"


bool daemonMode = false;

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

  QCommandLineParser parser;
  parser.setApplicationDescription("The application for downloading and parsing data from 102/212/SI-3K TMFC devices.");
  parser.addHelpOption();

  QCommandLineOption daemonOption("daemon", "Run program in noGUI daemon mode");
  parser.addOption(daemonOption);

  QCommandLineOption reportOption("report", "Run program with only the report function");
  parser.addOption(reportOption);

  parser.addPositionalArgument("device", "Launch the application assuming the specified device is already found");

  parser.process(a);



  std::pair<QString, QString> daemonModeArg;
  bool daemonMode = parser.isSet(daemonOption);


  QString deviceType;
  if(!parser.positionalArguments().isEmpty())
      deviceType = parser.positionalArguments().first();

  QMap<QString,QString> args;
  args["daemon"] = daemonMode ? "true" : "false";
  args["device"] = deviceType;
  ApplicationContext appContext(nullptr);
  QQmlApplicationEngine engine;

  appContext.registerContextToQml(engine, appContext);

  return a.exec();
}
