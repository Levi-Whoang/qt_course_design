#include "ui/MainWindow.h"
#include "common/AppInfo.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("智能家居与环境物联网综合管理平台 v%1").arg(SmartHome::kAppVersion));
    resize(1280, 800);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    auto *label = new QLabel(QStringLiteral("SmartHomeClient 工程骨架初始化完成"), central);
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);
    setCentralWidget(central);
}
