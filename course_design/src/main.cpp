#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SmartHomeClient"));
    app.setOrganizationName(QStringLiteral("SmartHomeIoT"));
    SmartHome::Theme::applyLightTheme(app);

    MainWindow window;
    window.show();
    return app.exec();
}
