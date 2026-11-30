#pragma once

#include <QMainWindow>

class SimulatorWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit SimulatorWindow(QWidget *parent = nullptr);
    ~SimulatorWindow() override = default;
};
