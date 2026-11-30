#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

namespace SmartHome {

class BarChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit BarChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setUnit(const QString &unit);
    void setWarningThreshold(double threshold);
    void setBars(const QList<QPair<QString, double>> &bars);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_title = QStringLiteral("多房间平均功率排行");
    QString m_unit = QStringLiteral("W");
    double m_warningThreshold = 2000.0;
    QList<QPair<QString, double>> m_bars;
};

} // namespace SmartHome
