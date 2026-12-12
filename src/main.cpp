// SPDX-License-Identifier: GPL-3.0-or-later
#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QLocale>
#include <QTimer>
#include <QTranslator>
#include <QLibraryInfo>
#include <QMessageBox>
#include <unistd.h>
int main(int argc,char **argv) {
    QApplication app(argc,argv);
    QCoreApplication::setApplicationName("DNO.DiskHealth");
    QCoreApplication::setOrganizationName("DNO");
    QCoreApplication::setApplicationVersion("0.4.0");
    QCommandLineParser parser;parser.addHelpOption();parser.addVersionOption();
    parser.addOption({"demo","Synthetic demonstration; no hardware access"});
    parser.addOption({"lang","Interface language: ru or en","language"});
    parser.addOption({"smoke-test","Run a short offscreen demo UI check"});
    parser.addOption({"screenshot","Save demo screenshot and quit","path"});
    parser.addOption({"preview-tab","Demo screenshot tab index","index","0"});
    parser.addOption({"preview-disk","Demo screenshot drive index","index","0"});
    parser.addOption({"preview-dark","Dark demo screenshot"});
    parser.process(app);
    bool demo=parser.isSet("demo")||parser.isSet("smoke-test")||parser.isSet("screenshot");
    if(geteuid()==0&&!demo){qCritical("Run the GUI as an ordinary user. Use --demo for an offline preview.");return 1;}
    bool ru=parser.isSet("lang")?parser.value("lang")=="ru":QLocale::system().language()==QLocale::Russian;
    QTranslator qtTranslator;
    if(ru && qtTranslator.load("qtbase_ru",QLibraryInfo::location(QLibraryInfo::TranslationsPath)))app.installTranslator(&qtTranslator);
    Window window(demo,ru);window.show();
    if(parser.isSet("screenshot"))QTimer::singleShot(1200,&window,[&]{window.previewPage(parser.value("preview-tab").toInt(),parser.value("preview-disk").toInt(),parser.isSet("preview-dark"));});
    if(parser.isSet("smoke-test")||parser.isSet("screenshot")) QTimer::singleShot(4000,&app,[&]{
        if(!window.hasReading()) {qCritical("Demo did not display diagnostic data");app.exit(3);}
        else if(parser.isSet("screenshot")&&!window.grab().save(parser.value("screenshot"))) app.exit(2);
        else app.quit();
    });
    return app.exec();
}

