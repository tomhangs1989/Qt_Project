#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QJsonObject>
#include <QJsonArray>
#include <QList>
#include <QDateTime>

// SQLite 数据持久化：宠物档案、喂食计划、投喂记录、环境历史、告警事件、配置
class DatabaseManager : public QObject
{
    Q_OBJECT
public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    bool open(const QString &path);
    QString databasePath() const { return m_path; }
    void close();
    bool initSchema();
    void seedDemoData();

    // 宠物档案
    QList<QJsonObject> pets();
    bool addPet(const QString &name, const QString &species, const QString &breed,
                int age, double weight, const QString &note);
    bool updatePet(int id, const QString &name, const QString &species, const QString &breed,
                   int age, double weight, const QString &note);
    bool removePet(int id);
    QList<QJsonObject> petNames();

    // 喂食计划
    QList<QJsonObject> plans();
    bool addPlan(int petId, const QString &time, int amount);
    bool removePlan(int id);
    bool setPlanEnabled(int id, bool enabled);

    // 投喂记录
    QList<QJsonObject> feedingRecords(int limit = 200);
    int addFeedingRecord(int petId, const QString &petName, int amount,
                         const QString &source, const QString &status);
    bool updateFeedingRecordStatus(int id, const QString &status);
    QJsonObject feedingRecord(int id);

    // 环境历史
    QList<QJsonObject> envHistory(const QDateTime &from, const QDateTime &to);
    bool appendEnvHistory(double temperature, double humidity,
                          double foodLevel, double waterLevel);

    // 告警事件
    bool addEvent(const QString &level, const QString &type, const QString &message);
    QList<QJsonObject> events(int limit = 100);
    bool confirmEvent(int id);

    // 配置（阈值等）
    QString configValue(const QString &key, const QString &def = QString());
    void setConfigValue(const QString &key, const QString &value);

private:
    QJsonObject rowToObject(const class QSqlQuery &q, const QStringList &cols) const;
    QSqlDatabase m_db;
    QString m_path;
};

#endif // DATABASEMANAGER_H
