#pragma once

#include <QColor>
#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

namespace SmartHome {

struct ChartSeries {
    QString name;
    QColor color;
    QList<QPair<qint64, double>> points; // (timestampMs, value)
};

class TrendChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit TrendChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setUnit(const QString &unit);
    void setSeries(const QList<ChartSeries> &series);
    void clear();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QString m_title = QStringLiteral("实时与历史趋势曲线");
    QString m_unit;
    QList<ChartSeries> m_series;
    QPoint m_hoverPos = {-1, -1};
};

} // namespace SmartHome
