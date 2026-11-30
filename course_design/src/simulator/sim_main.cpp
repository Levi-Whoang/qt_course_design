#include "simulator/SimulatorWindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SmartHomeSimulator"));
    app.setOrganizationName(QStringLiteral("SmartHomeIoT"));

    SimulatorWindow window;
    window.show();
    return app.exec();
}
