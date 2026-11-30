#include "simulator/SimulatorWindow.h"
#include "ui/Theme.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SmartHomeSimulator"));
    app.setOrganizationName(QStringLiteral("SmartHomeIoT"));
    SmartHome::Theme::applyLightTheme(app);

    SimulatorWindow window;
    window.show();
    return app.exec();
}
