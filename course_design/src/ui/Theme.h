#pragma once

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QPalette>
#include <QString>
#include <QStyleFactory>
#include <QStyleHints>

namespace SmartHome::Theme {

inline QString appStyleSheet()
{
    return QStringLiteral(R"(
        QWidget {
            color: #0f172a;
            font-family: "Microsoft YaHei UI", "Segoe UI", sans-serif;
            font-size: 13px;
        }
        QMainWindow, QWidget#MainCanvas {
            background-color: #f1f5f9;
            color: #0f172a;
        }
        QScrollArea, QScrollArea > QWidget > QWidget {
            background-color: transparent;
            border: none;
        }
        QLabel {
            color: #0f172a;
            background-color: transparent;
        }
        QCheckBox, QRadioButton {
            color: #0f172a;
            background-color: transparent;
            spacing: 6px;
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
            margin-top: 10px;
            padding: 16px 12px 10px 12px;
            font-weight: 600;
            color: #1e293b;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            left: 12px;
            top: 2px;
            padding: 0 6px;
            background-color: #ffffff;
            color: #334155;
        }
        QTabWidget::pane {
            background-color: #ffffff;
            border: 1px solid #e2e8f0;
            border-radius: 8px;
            top: -1px;
        }
        QTabBar::tab {
            background-color: #e2e8f0;
            color: #334155;
            padding: 8px 18px;
            margin-right: 4px;
            border-top-left-radius: 8px;
            border-top-right-radius: 8px;
            font-weight: 500;
        }
        QTabBar::tab:selected {
            background-color: #ffffff;
            color: #2563eb;
            font-weight: 700;
            border: 1px solid #e2e8f0;
            border-bottom: 2px solid #2563eb;
        }
        QTabBar::tab:hover:!selected {
            background-color: #cbd5e1;
            color: #0f172a;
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
            color: #0f172a;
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
            color: #0f172a;
            border: 1px solid #cbd5e1;
            border-radius: 6px;
            padding: 5px 8px;
            min-height: 22px;
            selection-background-color: #2563eb;
            selection-color: #ffffff;
        }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QTimeEdit:focus {
            border-color: #2563eb;
        }
        QComboBox QAbstractItemView {
            background-color: #ffffff;
            color: #0f172a;
            border: 1px solid #cbd5e1;
            selection-background-color: #dbeafe;
            selection-color: #0f172a;
        }
        QTableView, QTableWidget, QListWidget {
            background-color: #ffffff;
            alternate-background-color: #f8fafc;
            color: #0f172a;
            border: 1px solid #e2e8f0;
            border-radius: 8px;
            gridline-color: #e2e8f0;
            selection-background-color: #dbeafe;
            selection-color: #0f172a;
        }
        QTableView::item, QTableWidget::item, QListWidget::item {
            padding: 4px 6px;
        }
        QTableView::item:selected, QTableWidget::item:selected, QListWidget::item:selected {
            background-color: #dbeafe;
            color: #0f172a;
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
        QProgressBar {
            background-color: #e2e8f0;
            color: #0f172a;
            border: 1px solid #cbd5e1;
            border-radius: 6px;
            text-align: center;
            min-height: 20px;
            font-weight: 600;
        }
        QProgressBar::chunk {
            background-color: #3b82f6;
            border-radius: 5px;
        }
        QSlider::groove:horizontal {
            height: 6px;
            background: #cbd5e1;
            border-radius: 3px;
        }
        QSlider::handle:horizontal {
            background: #2563eb;
            border: 2px solid #ffffff;
            width: 16px;
            height: 16px;
            margin: -6px 0;
            border-radius: 9px;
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
        QToolTip {
            background-color: #0f172a;
            color: #f8fafc;
            border: 1px solid #334155;
            padding: 4px 8px;
            border-radius: 4px;
        }
    )");
}

inline void applyLightTheme(QApplication &app)
{
    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        app.setStyle(fusion);
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    app.styleHints()->setColorScheme(Qt::ColorScheme::Light);
#endif

    QPalette pal;
    pal.setColor(QPalette::Window, QColor(QStringLiteral("#f1f5f9")));
    pal.setColor(QPalette::WindowText, QColor(QStringLiteral("#0f172a")));
    pal.setColor(QPalette::Base, QColor(QStringLiteral("#ffffff")));
    pal.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#f8fafc")));
    pal.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#0f172a")));
    pal.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#f8fafc")));
    pal.setColor(QPalette::Text, QColor(QStringLiteral("#0f172a")));
    pal.setColor(QPalette::Button, QColor(QStringLiteral("#ffffff")));
    pal.setColor(QPalette::ButtonText, QColor(QStringLiteral("#0f172a")));
    pal.setColor(QPalette::BrightText, QColor(QStringLiteral("#dc2626")));
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#dbeafe")));
    pal.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#0f172a")));
    pal.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#94a3b8")));

    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#94a3b8")));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(QStringLiteral("#94a3b8")));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#94a3b8")));
    app.setPalette(pal);

    app.setStyleSheet(appStyleSheet());
}

} // namespace SmartHome::Theme
