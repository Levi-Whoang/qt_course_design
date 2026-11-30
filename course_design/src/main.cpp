#include "ui/MainWindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SmartHomeClient"));
    app.setOrganizationName(QStringLiteral("SmartHomeIoT"));

    MainWindow window;
    window.show();
    return app.exec();
}
