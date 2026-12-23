#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonObject>
#include <QHash>
#include <QSet>

class QListWidget;
class QStackedWidget;
class QTimer;
class DatabaseManager;
class DeviceLink;
class DashboardPage;
class PetsPage;
class FeedingPage;
class EnvironmentPage;
class LogPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    void captureAll(const QString &dir);
    void manualFeed(int petId, const QString &petName, int amount,
                    const QString &source = "手动", bool silent = false);

private slots:
    void onTelemetry(const QJsonObject &obj);
    void onHeartbeat(const QJsonObject &obj);
    void onEvent(const QJsonObject &obj);
    void onResponse(const QJsonObject &obj);
    void onDeviceConnected(const QString &deviceId, const QString &addr);
    void onDeviceDisconnected(const QString &deviceId);
    void onDeviceOffline(const QString &deviceId);
    void onCommandTimeout(int seq, const QString &command);

private slots:
    void checkFeedingPlans();

private:
    void setupUi();
    void checkThresholds(const QJsonObject &payload);
    void updateStatistics();
    void addDashboardEvent(const QString &level, const QString &message);

    DatabaseManager *m_db;
    DeviceLink *m_link;
    QListWidget *m_nav;
    QStackedWidget *m_stack;
    QTimer *m_planTimer = nullptr;

    DashboardPage *m_dashboard;
    PetsPage *m_pets;
    FeedingPage *m_feeding;
    EnvironmentPage *m_env;
    LogPage *m_log;

    QJsonObject m_thresholds;
    bool m_tempHighActive = false;
    bool m_tempLowActive = false;
    bool m_foodLowActive = false;
    bool m_waterLowActive = false;
    // 命令序号 → 投喂记录ID 的映射，用于将应答/完成事件精确回写到对应记录
    QHash<int, int> m_seqToRecord;
    // 已触发的喂食计划去重键（日期|时刻|计划ID），避免同一分钟重复下发
    QSet<QString> m_firedPlanKeys;
};

#endif // MAINWINDOW_H
