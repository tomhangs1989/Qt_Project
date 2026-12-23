#ifndef ENVIRONMENTPAGE_H
#define ENVIRONMENTPAGE_H

#include <QWidget>
#include <QJsonObject>
#include <QDateTime>

class DatabaseManager;
class TableModel;
class QLabel;
class QTableView;
class QDoubleSpinBox;

namespace QtCharts {
class QChart;
class QChartView;
class QLineSeries;
class QDateTimeAxis;
class QValueAxis;
}

// 环境监测页：实时温湿度、历史曲线（Qt Charts）、阈值配置、告警列表
class EnvironmentPage : public QWidget
{
    Q_OBJECT
public:
    explicit EnvironmentPage(DatabaseManager *db, QWidget *parent = nullptr);

    void loadHistory();
    void onTelemetry(const QJsonObject &obj);
    void refreshAlarms();
    QJsonObject currentThresholds() const;

signals:
    void thresholdApplied(const QJsonObject &params);

private:
    void applyThreshold();

    DatabaseManager *m_db;
    QLabel *m_tempValue;
    QLabel *m_humValue;

    QtCharts::QChart *m_chart;
    QtCharts::QChartView *m_chartView;
    QtCharts::QLineSeries *m_tempSeries;
    QtCharts::QLineSeries *m_humSeries;
    QtCharts::QDateTimeAxis *m_axisX;
    QtCharts::QValueAxis *m_axisY;

    QDoubleSpinBox *m_tempHigh;
    QDoubleSpinBox *m_tempLow;
    QDoubleSpinBox *m_humHigh;
    QDoubleSpinBox *m_humLow;
    QDoubleSpinBox *m_foodLow;
    QDoubleSpinBox *m_waterLow;

    TableModel *m_alarmModel;
    QTableView *m_alarmView;
};

#endif // ENVIRONMENTPAGE_H
