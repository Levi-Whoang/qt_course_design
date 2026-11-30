#pragma once

#include <QString>

namespace SmartHome::Theme {

inline QString appStyleSheet()
{
    return QStringLiteral(R"(
        QMainWindow, QWidget#MainCanvas {
            background-color: #f1f5f9;
            color: #0f172a;
            font-family: "Microsoft YaHei UI", "Segoe UI", sans-serif;
            font-size: 13px;
        }
        QFrame#Sidebar {
            background-color: #0f172a;
            border-right: 1px solid #1e293b;
        }
        QLabel#BrandTitle {
            color: #f8fafc;
            font-size: 16px;
            font-weight: 700;
            padding: 4px 0px;
        }
        QLabel#BrandSub {
            color: #94a3b8;
            font-size: 11px;
        }
        QPushButton[navBtn="true"] {
            background-color: transparent;
            color: #cbd5e1;
            border: none;
            border-radius: 8px;
            text-align: left;
            padding: 11px 14px;
            font-size: 13px;
            font-weight: 500;
        }
        QPushButton[navBtn="true"]:hover {
            background-color: #1e293b;
            color: #ffffff;
        }
        QPushButton[navBtn="true"][active="true"] {
            background-color: #2563eb;
            color: #ffffff;
            font-weight: 600;
        }
        QFrame#TopBar {
            background-color: #ffffff;
            border-bottom: 1px solid #e2e8f0;
        }
        QLabel#PageTitle {
            font-size: 17px;
            font-weight: 700;
            color: #0f172a;
        }
        QFrame[card="true"] {
            background-color: #ffffff;
            border: 1px solid #e2e8f0;
            border-radius: 10px;
        }
        QGroupBox {
            background-color: #ffffff;
            border: 1px solid #e2e8f0;
            border-radius: 10px;
            margin-top: 14px;
            padding: 12px 12px 10px 12px;
            font-weight: 600;
            color: #1e293b;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
            color: #334155;
        }
        QPushButton {
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            border-radius: 6px;
            padding: 7px 14px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: #1d4ed8;
        }
        QPushButton:disabled {
            background-color: #cbd5e1;
            color: #64748b;
        }
        QPushButton[secondary="true"] {
            background-color: #f8fafc;
            color: #334155;
            border: 1px solid #cbd5e1;
        }
        QPushButton[secondary="true"]:hover {
            background-color: #e2e8f0;
        }
        QPushButton[danger="true"] {
            background-color: #dc2626;
            color: #ffffff;
        }
        QPushButton[danger="true"]:hover {
            background-color: #b91c1c;
        }
        QPushButton[success="true"] {
            background-color: #16a34a;
            color: #ffffff;
        }
        QPushButton[success="true"]:hover {
            background-color: #15803d;
        }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTimeEdit {
            background-color: #ffffff;
            border: 1px solid #cbd5e1;
            border-radius: 6px;
            padding: 5px 8px;
            min-height: 22px;
        }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus {
            border-color: #2563eb;
        }
        QTableView, QTableWidget {
            background-color: #ffffff;
            alternate-background-color: #f8fafc;
            border: 1px solid #e2e8f0;
            border-radius: 8px;
            gridline-color: #e2e8f0;
            selection-background-color: #dbeafe;
            selection-color: #0f172a;
        }
        QHeaderView::section {
            background-color: #f8fafc;
            color: #334155;
            font-weight: 600;
            padding: 7px 8px;
            border: none;
            border-bottom: 1px solid #e2e8f0;
            border-right: 1px solid #f1f5f9;
        }
        QPlainTextEdit, QTextEdit {
            background-color: #0f172a;
            color: #e2e8f0;
            border: 1px solid #1e293b;
            border-radius: 8px;
            font-family: Consolas, "Courier New", monospace;
            font-size: 12px;
            padding: 6px;
        }
        QStatusBar {
            background-color: #ffffff;
            border-top: 1px solid #e2e8f0;
            color: #334155;
        }
    )");
}

} // namespace SmartHome::Theme
