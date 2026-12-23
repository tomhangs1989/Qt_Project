#include "databasemanager.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QVariant>
#include <QDateTime>
#include <QDebug>
#include <QRandomGenerator>

DatabaseManager::DatabaseManager(QObject *parent) : QObject(parent)
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::open(const QString &path)
{
    m_path = path;
    m_db = QSqlDatabase::addDatabase("QSQLITE", "petfeeder");
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        qWarning() << "open db failed:" << m_db.lastError().text();
        return false;
    }
    return initSchema();
}

void DatabaseManager::close()
{
    if (m_db.isOpen()) {
        m_db.close();
        QSqlDatabase::removeDatabase("petfeeder");
    }
}

bool DatabaseManager::initSchema()
{
    QSqlQuery q(m_db);
    const QStringList statements = {
        "CREATE TABLE IF NOT EXISTS pets ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " name TEXT NOT NULL, species TEXT, breed TEXT,"
        " age INTEGER, weight REAL, note TEXT, created_at TEXT)",
        "CREATE TABLE IF NOT EXISTS feeding_plans ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " pet_id INTEGER, time TEXT, amount INTEGER,"
        " enabled INTEGER DEFAULT 1, created_at TEXT)",
        "CREATE TABLE IF NOT EXISTS feeding_records ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " pet_id INTEGER, pet_name TEXT, amount INTEGER,"
        " source TEXT, status TEXT, time TEXT)",
        "CREATE TABLE IF NOT EXISTS env_history ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " ts TEXT, temperature REAL, humidity REAL,"
        " food_level REAL, water_level REAL)",
        "CREATE TABLE IF NOT EXISTS events ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " ts TEXT, level TEXT, type TEXT, message TEXT,"
        " confirmed INTEGER DEFAULT 0)",
        "CREATE TABLE IF NOT EXISTS config ("
        " key TEXT PRIMARY KEY, value TEXT)"
    };
    for (const QString &s : statements) {
        if (!q.exec(s)) {
            qWarning() << "initSchema failed:" << q.lastError().text() << s;
            return false;
        }
    }
    return true;
}

void DatabaseManager::seedDemoData()
{
    if (!pets().isEmpty())
        return;

    addPet("豆豆", "犬", "柯基", 3, 12.5, "活泼好动，每日两餐");
    addPet("咪咪", "猫", "英短", 2, 4.2, "挑食，注意饮水");

    QList<QJsonObject> ps = pets();
    if (!ps.isEmpty())
        addPlan(ps.first().value("id").toInt(), "08:00", 30);
    if (ps.size() > 1)
        addPlan(ps.at(1).value("id").toInt(), "18:30", 20);

    // 回填近 60 分钟环境历史（按模拟规则随机游走，便于历史曲线展示）
    QRandomGenerator *rng = QRandomGenerator::global();
    double t = 25.0, h = 50.0;
    QDateTime now = QDateTime::currentDateTime();
    for (int i = 60; i >= 1; --i) {
        t += (rng->generateDouble() - 0.5) * 0.6;
        h += (rng->generateDouble() - 0.5) * 3.0;
        t = qBound(15.0, t, 40.0);
        h = qBound(20.0, h, 95.0);
        QSqlQuery q(m_db);
        q.prepare("INSERT INTO env_history(ts, temperature, humidity, food_level, water_level) "
                  "VALUES(?,?,?,?,?)");
        q.addBindValue(now.addSecs(-60 * i).toString("yyyy-MM-dd HH:mm:ss"));
        q.addBindValue(qRound(t * 100.0) / 100.0);
        q.addBindValue(qRound(h * 100.0) / 100.0);
        q.addBindValue(qRound((72.0 - i * 0.08) * 10.0) / 10.0);
        q.addBindValue(qRound((65.0 - i * 0.05) * 10.0) / 10.0);
        q.exec();
    }
}

QJsonObject DatabaseManager::rowToObject(const QSqlQuery &q, const QStringList &cols) const
{
    QJsonObject o;
    for (const QString &c : cols) {
        QVariant v = q.value(c);
        if (v.type() == QVariant::Double)
            o.insert(c, v.toDouble());
        else if (v.type() == QVariant::Int || v.type() == QVariant::LongLong)
            o.insert(c, v.toLongLong());
        else
            o.insert(c, v.toString());
    }
    return o;
}

QList<QJsonObject> DatabaseManager::pets()
{
    QList<QJsonObject> list;
    QSqlQuery q(m_db);
    q.exec("SELECT id,name,species,breed,age,weight,note,created_at FROM pets ORDER BY id");
    const QStringList cols = {"id","name","species","breed","age","weight","note","created_at"};
    while (q.next())
        list.append(rowToObject(q, cols));
    return list;
}

bool DatabaseManager::addPet(const QString &name, const QString &species, const QString &breed,
                             int age, double weight, const QString &note)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO pets(name,species,breed,age,weight,note,created_at) "
              "VALUES(?,?,?,?,?,?,?)");
    q.addBindValue(name); q.addBindValue(species); q.addBindValue(breed);
    q.addBindValue(age); q.addBindValue(weight); q.addBindValue(note);
    q.addBindValue(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    return q.exec();
}

bool DatabaseManager::updatePet(int id, const QString &name, const QString &species,
                                const QString &breed, int age, double weight, const QString &note)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE pets SET name=?,species=?,breed=?,age=?,weight=?,note=? WHERE id=?");
    q.addBindValue(name); q.addBindValue(species); q.addBindValue(breed);
    q.addBindValue(age); q.addBindValue(weight); q.addBindValue(note); q.addBindValue(id);
    return q.exec();
}

bool DatabaseManager::removePet(int id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM pets WHERE id=?");
    q.addBindValue(id);
    return q.exec();
}

QList<QJsonObject> DatabaseManager::petNames()
{
    QList<QJsonObject> list;
    QSqlQuery q(m_db);
    q.exec("SELECT id,name FROM pets ORDER BY id");
    const QStringList cols = {"id","name"};
    while (q.next())
        list.append(rowToObject(q, cols));
    return list;
}

QList<QJsonObject> DatabaseManager::plans()
{
    QList<QJsonObject> list;
    QSqlQuery q(m_db);
    q.exec("SELECT p.id, p.pet_id, p.time, p.amount, p.enabled, p.created_at, "
           "COALESCE((SELECT name FROM pets WHERE id=p.pet_id),'') AS pet_name "
           "FROM feeding_plans p ORDER BY p.time");
    const QStringList cols = {"id","pet_id","time","amount","enabled","created_at","pet_name"};
    while (q.next())
        list.append(rowToObject(q, cols));
    return list;
}

bool DatabaseManager::addPlan(int petId, const QString &time, int amount)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO feeding_plans(pet_id,time,amount,enabled,created_at) "
              "VALUES(?,?,?,1,?)");
    q.addBindValue(petId); q.addBindValue(time); q.addBindValue(amount);
    q.addBindValue(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    return q.exec();
}

bool DatabaseManager::removePlan(int id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM feeding_plans WHERE id=?");
    q.addBindValue(id);
    return q.exec();
}

bool DatabaseManager::setPlanEnabled(int id, bool enabled)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE feeding_plans SET enabled=? WHERE id=?");
    q.addBindValue(enabled ? 1 : 0);
    q.addBindValue(id);
    return q.exec();
}

QList<QJsonObject> DatabaseManager::feedingRecords(int limit)
{
    QList<QJsonObject> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT id,pet_id,pet_name,amount,source,status,time "
              "FROM feeding_records ORDER BY id DESC LIMIT ?");
    q.addBindValue(limit);
    q.exec();
    const QStringList cols = {"id","pet_id","pet_name","amount","source","status","time"};
    while (q.next())
        list.append(rowToObject(q, cols));
    return list;
}

int DatabaseManager::addFeedingRecord(int petId, const QString &petName, int amount,
                                      const QString &source, const QString &status)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO feeding_records(pet_id,pet_name,amount,source,status,time) "
              "VALUES(?,?,?,?,?,?)");
    q.addBindValue(petId); q.addBindValue(petName); q.addBindValue(amount);
    q.addBindValue(source); q.addBindValue(status);
    q.addBindValue(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    if (!q.exec())
        return -1;
    return q.lastInsertId().toInt();
}

bool DatabaseManager::updateFeedingRecordStatus(int id, const QString &status)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE feeding_records SET status=? WHERE id=?");
    q.addBindValue(status); q.addBindValue(id);
    return q.exec();
}

QJsonObject DatabaseManager::feedingRecord(int id)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT id,pet_id,pet_name,amount,source,status,time "
              "FROM feeding_records WHERE id=?");
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        const QStringList cols = {"id","pet_id","pet_name","amount","source","status","time"};
        return rowToObject(q, cols);
    }
    return QJsonObject();
}

QList<QJsonObject> DatabaseManager::envHistory(const QDateTime &from, const QDateTime &to)
{
    QList<QJsonObject> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT ts,temperature,humidity,food_level,water_level "
              "FROM env_history WHERE ts>=? AND ts<=? ORDER BY ts");
    q.addBindValue(from.toString("yyyy-MM-dd HH:mm:ss"));
    q.addBindValue(to.toString("yyyy-MM-dd HH:mm:ss"));
    q.exec();
    const QStringList cols = {"ts","temperature","humidity","food_level","water_level"};
    while (q.next())
        list.append(rowToObject(q, cols));
    return list;
}

bool DatabaseManager::appendEnvHistory(double temperature, double humidity,
                                       double foodLevel, double waterLevel)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO env_history(ts,temperature,humidity,food_level,water_level) "
              "VALUES(?,?,?,?,?)");
    q.addBindValue(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    q.addBindValue(temperature); q.addBindValue(humidity);
    q.addBindValue(foodLevel); q.addBindValue(waterLevel);
    return q.exec();
}

bool DatabaseManager::addEvent(const QString &level, const QString &type, const QString &message)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO events(ts,level,type,message,confirmed) VALUES(?,?,?,?,0)");
    q.addBindValue(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    q.addBindValue(level); q.addBindValue(type); q.addBindValue(message);
    return q.exec();
}

QList<QJsonObject> DatabaseManager::events(int limit)
{
    QList<QJsonObject> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT id,ts,level,type,message,confirmed FROM events ORDER BY id DESC LIMIT ?");
    q.addBindValue(limit);
    q.exec();
    const QStringList cols = {"id","ts","level","type","message","confirmed"};
    while (q.next())
        list.append(rowToObject(q, cols));
    return list;
}

bool DatabaseManager::confirmEvent(int id)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE events SET confirmed=1 WHERE id=?");
    q.addBindValue(id);
    return q.exec();
}

QString DatabaseManager::configValue(const QString &key, const QString &def)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT value FROM config WHERE key=?");
    q.addBindValue(key);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return def;
}

void DatabaseManager::setConfigValue(const QString &key, const QString &value)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT OR REPLACE INTO config(key,value) VALUES(?,?)");
    q.addBindValue(key); q.addBindValue(value);
    q.exec();
}
