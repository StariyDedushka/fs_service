#include "application/applicationcontext.h"
#include <QDir>
#include <QApplication>
#include "logging.h"

bool enableMainFunctionality  =  true;
bool enableSaveToDb  =  false;

class Logger;
class ApplicationContext;


int main(int argc, char *argv[])
{
  QDir dir("logs");
  dir.mkpath(".");

  QApplication a(argc, argv);
  ApplicationContext appContext;
  QQmlApplicationEngine engine;
  appContext.registerContextToQml(engine, appContext);

  QCommandLineParser parser;
  parser.setApplicationDescription("The application for downloading and parsing data from 102/212 TMFC devices.");
  parser.addHelpOption();

  QCommandLineOption versionOption("version", "Set the version to turn saving to database on/off ", "V02.28.8R5");
  parser.addOption(versionOption);

  QCommandLineOption setupOption("setup", "Run program with full functionality");
  parser.addOption(setupOption);

  QCommandLineOption reportOption("report", "Run program with only the report function");
  parser.addOption(reportOption);

  parser.process(a);

  if (parser.isSet(versionOption)) {
      QString versionValue  =  parser.value(versionOption);
      qDebug() << "Version specified:" << versionValue;
      //here we check version
      if(versionValue  ==  "V02.28.8R5"){
          enableSaveToDb = false;
        }else{
          enableSaveToDb = true;
        }
    } else {
      qDebug() << "Version parameter not specified.";
      Logger::logInfo("Version parameter not specified.");
    }

  if (parser.isSet(setupOption)) {
      enableMainFunctionality = true;
    }else if(parser.isSet(reportOption)){
      enableMainFunctionality = false;
    }



  return a.exec();
}
