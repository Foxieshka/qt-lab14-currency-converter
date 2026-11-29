#include <QApplication>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Имя и организация задают путь QStandardPaths::AppDataLocation,
    // в котором приложение хранит JSON-кэш курсов.
    QCoreApplication::setOrganizationName(QStringLiteral("SKFU"));
    QCoreApplication::setApplicationName(QStringLiteral("CurrencyConverter"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));

    MainWindow window;
    window.show();

    return app.exec();
}
