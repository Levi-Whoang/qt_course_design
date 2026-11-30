#include "simulator/SimulatorWindow.h"
#include "common/AppInfo.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

SimulatorWindow::SimulatorWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("智能家居设备模拟器与可视化调试端 v%1").arg(SmartHome::kAppVersion));
    resize(1120, 720);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    auto *label = new QLabel(QStringLiteral("SmartHomeSimulator 工程骨架初始化完成"), central);
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);
    setCentralWidget(central);
}
