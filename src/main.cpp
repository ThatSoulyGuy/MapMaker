#include "ui/MainWindow.hpp"

#include <QApplication>
#include <QSurfaceFormat>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QSurfaceFormat format;

    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);

    QSurfaceFormat::setDefaultFormat(format);

    QApplication application(argc, argv);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();

    for (const QString &locale : uiLanguages)
    {
        const QString baseName = "MapMaker_" + QLocale(locale).name();

        if (translator.load(":/i18n/" + baseName))
        {
            application.installTranslator(&translator);
            break;
        }
    }

    MainWindow window;

    window.show();

    return application.exec();
}
