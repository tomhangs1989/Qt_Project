#ifndef DASHBOARDPAGE_H
#define DASHBOARDPAGE_H

#include <QWidget>
#include <QJsonObject>
#include <QDateTime>

class QLabel;
class QProgressBar;
class QListWidget;

// 首页看板：设备在线状态、实时环境/余量指标、一键投喂、最近事件
class DashboardPage : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardPage(QWidget *parent = nullptr);

    void updateTelemetry(const QJsonObject &payload);
    void setConnectionState(bool connected, const QString &info);
    void setLastHeartbeat(const QDateTime &dt);
    void addEventLine(const QString &level, const QString &message);
    void setStatistics(int petCount, int todayFeedCount, int alarmCount);

signals:
    void quickFeed(int amount);

private:
    QLabel *m_connDot = nullptr;
    QLabel *m_connInfo = nullptr;
    QLabel *m_heartbeat = nullptr;

    QLabel *m_tempValue = nullptr;
    QLabel *m_humValue = nullptr;
    QProgressBar *m_foodBar = nullptr;
    QProgressBar *m_waterBar = nullptr;
    QLabel *m_foodValue = nullptr;
    QLabel *m_waterValue = nullptr;

    QLabel *m_statLabel = nullptr;
    QListWidget *m_events = nullptr;
};

#endif // DASHBOARDPAGE_H
