#include "mainwindow.h"

#include "databasemanager.h"
#include "devicelink.h"
#include "dashboardpage.h"
#include "petspage.h"
#include "feedingpage.h"
#include "environmentpage.h"
#include "logpage.h"

#include <QListWidget>
#include <QStackedWidget>
#include <QHBoxLayout>
#include <QStatusBar>
#include <QApplication>
#include <QDir>
#include <QTimer>
#include <QDateTime>
#include <QMessageBox>
#include <QPixmap>
#include <QJsonObject>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("智能宠物喂养与环境监测系统");
    resize(1280, 800);

    m_db = new DatabaseManager(this);
    QString dbPath = QCoreApplication::applicationDirPath() + "/petfeeder.db";
    if (!m_db->open(dbPath))
        qWarning() << "database open failed";
    m_db->seedDemoData();

    // 加载阈值配置
    m_thresholds.insert("temp_high", m_db->configValue("temp_high", "30").toDouble());
    m_thresholds.insert("temp_low", m_db->configValue("temp_low", "15").toDouble());
    m_thresholds.insert("hum_high", m_db->configValue("hum_high", "70").toDouble());
    m_thresholds.insert("hum_low", m_db->configValue("hum_low", "30").toDouble());
    m_thresholds.insert("food_low", m_db->configValue("food_low", "20").toDouble());
    m_thresholds.insert("water_low", m_db->configValue("water_low", "20").toDouble());

    m_link = new DeviceLink(8899, this);

    setupUi();
    statusBar()->showMessage("就绪");

    // 页面初始数据
    m_pets->refresh();
    m_feeding->refresh();
    m_env->loadHistory();
    m_env->refreshAlarms();
    updateStatistics();

    // 设备通信信号
    connect(m_link, &DeviceLink::telemetryReceived, this, &MainWindow::onTelemetry);
    connect(m_link, &DeviceLink::heartbeatReceived, this, &MainWindow::onHeartbeat);
    connect(m_link, &DeviceLink::eventReceived, this, &MainWindow::onEvent);
    connect(m_link, &DeviceLink::responseReceived, this, &MainWindow::onResponse);
    connect(m_link, &DeviceLink::deviceConnected, this, &MainWindow::onDeviceConnected);
    connect(m_link, &DeviceLink::deviceDisconnected, this, &MainWindow::onDeviceDisconnected);
    connect(m_link, &DeviceLink::deviceOffline, this, &MainWindow::onDeviceOffline);
    connect(m_link, &DeviceLink::commandTimeout, this, &MainWindow::onCommandTimeout);
    connect(m_link, &DeviceLink::rawMessage, this, [this](const QString &dir, const QString &text) {
        m_log->appendMessage(dir, text);
    });

    // 页面交互
    connect(m_dashboard, &DashboardPage::quickFeedAll, this, [this]() {
        const QList<QJsonObject> pets = m_db->pets();
        if (pets.isEmpty()) {
            QMessageBox::information(this, "提示", "请先在宠物档案中添加宠物。");
            return;
        }
        if (!m_link->isDeviceConnected()) {
            QMessageBox::warning(this, "提示", "喂食器设备未连接，无法下发投喂命令。\n请先启动设备模拟器。");
            return;
        }
        for (const QJsonObject &pet : pets)
            manualFeed(pet.value("id").toInt(), pet.value("name").toString(), 30, "自动", true);
        addDashboardEvent("info", QString("一键投喂：已为 %1 只宠物各下发 30g 投喂命令").arg(pets.size()));
    });
    connect(m_feeding, &FeedingPage::feedRequested, this,
            [this](int petId, const QString &petName, int amount) {
                manualFeed(petId, petName, amount, "手动");
            });
    connect(m_pets, &PetsPage::petsChanged, this, [this]() {
        m_feeding->refresh();
        updateStatistics();
    });
    connect(m_env, &EnvironmentPage::thresholdApplied, this, [this](const QJsonObject &params) {
        m_thresholds = params;
        if (m_link->isDeviceConnected())
            m_link->sendCommand("set_threshold", params);
    });
    connect(m_log, &LogPage::startServer, this, [this]() {
        if (m_link->startListen())
            m_log->setListeningState(true, "监听中 127.0.0.1:8899");
        statusBar()->showMessage("已启动监听 127.0.0.1:8899");
    });
    connect(m_log, &LogPage::stopServer, this, [this]() {
        m_link->stopListen();
        m_log->setListeningState(false, "服务未启动");
        statusBar()->showMessage("已停止监听");
    });

    // 启动监听
    if (m_link->startListen())
        m_log->setListeningState(true, "监听中 127.0.0.1:8899");
    statusBar()->showMessage("监听中 127.0.0.1:8899");

    // 喂食计划调度：每 20s 轮询一次，计划时间(HH:mm)到点自动投喂
    m_planTimer = new QTimer(this);
    connect(m_planTimer, &QTimer::timeout, this, &MainWindow::checkFeedingPlans);
    m_planTimer->start(20000);
}

void MainWindow::checkFeedingPlans()
{
    // 设备离线时跳过本轮，待重连后的轮询中（同一分钟内）再触发
    if (!m_link->isDeviceConnected())
        return;

    const QDateTime now = QDateTime::currentDateTime();
    const QString hhmm = now.toString("HH:mm");
    const QString dayKey = now.toString("yyyy-MM-dd");

    for (const QJsonObject &pl : m_db->plans()) {
        if (pl.value("enabled").toInt() != 1)
            continue;
        if (pl.value("time").toString() != hhmm)
            continue;
        const int planId = pl.value("id").toInt();
        const QString fireKey = dayKey + "|" + hhmm + "|" + QString::number(planId);
        if (m_firedPlanKeys.contains(fireKey))
            continue;
        m_firedPlanKeys.insert(fireKey);

        const int petId = pl.value("pet_id").toInt();
        const QString petName = pl.value("pet_name").toString();
        const int amount = pl.value("amount").toInt(30);
        manualFeed(petId, petName, amount, "自动", true);
        addDashboardEvent("info", QString("定时投喂：%1 %2g（计划 %3）")
                          .arg(petName).arg(amount).arg(hhmm));
    }
    // 去重键数量兜底，避免长期运行无限增长
    while (m_firedPlanKeys.size() > 500)
        m_firedPlanKeys.erase(m_firedPlanKeys.begin());
}

void MainWindow::setupUi()
{
    QWidget *central = new QWidget(this);
    QHBoxLayout *lay = new QHBoxLayout(central);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    // 左侧导航（宠物主题棕色系）
    m_nav = new QListWidget(central);
    m_nav->setFixedWidth(192);
    m_nav->setStyleSheet("QListWidget { background:#5D4037; color:#FFF8F0; border:none;"
                         " font-size:16px; outline:none; }"
                         "QListWidget::item { padding:16px 20px; border-bottom:1px solid #6D4C41; }"
                         "QListWidget::item:hover { background:#6D4C41; }"
                         "QListWidget::item:selected { background:#E67E22; color:#FFFFFF; }");
    m_nav->addItems({"首页看板", "宠物档案", "喂食控制", "环境监测", "通信日志"});

    m_stack = new QStackedWidget(central);
    m_dashboard = new DashboardPage(m_stack);
    m_pets = new PetsPage(m_db, m_stack);
    m_feeding = new FeedingPage(m_db, m_stack);
    m_env = new EnvironmentPage(m_db, m_stack);
    m_log = new LogPage(m_stack);
    m_stack->addWidget(m_dashboard);
    m_stack->addWidget(m_pets);
    m_stack->addWidget(m_feeding);
    m_stack->addWidget(m_env);
    m_stack->addWidget(m_log);

    connect(m_nav, &QListWidget::currentRowChanged, m_stack, &QStackedWidget::setCurrentIndex);

    lay->addWidget(m_nav);
    lay->addWidget(m_stack, 1);
    setCentralWidget(central);
    m_nav->setCurrentRow(0);
}

void MainWindow::onTelemetry(const QJsonObject &obj)
{
    QJsonObject payload = obj.value("payload").toObject();
    m_dashboard->updateTelemetry(payload);
    m_feeding->updateTelemetry(payload);
    m_env->onTelemetry(obj);
    m_dashboard->setConnectionState(true, "设备在线: " + m_link->deviceId());
    m_dashboard->setLastHeartbeat(QDateTime::currentDateTime());

    m_db->appendEnvHistory(payload.value("temperature").toDouble(),
                           payload.value("humidity").toDouble(),
                           payload.value("food_level").toDouble(),
                           payload.value("water_level").toDouble());
    checkThresholds(payload);
    updateStatistics();
}

void MainWindow::onHeartbeat(const QJsonObject &obj)
{
    Q_UNUSED(obj);
    m_dashboard->setConnectionState(true, "设备在线: " + m_link->deviceId());
    m_dashboard->setLastHeartbeat(QDateTime::currentDateTime());
}

void MainWindow::onEvent(const QJsonObject &obj)
{
    QJsonObject payload = obj.value("payload").toObject();
    QString event = payload.value("event").toString();
    if (event == "feed_completed") {
        double amount = payload.value("amount").toDouble();
        const int cmdSeq = payload.value("cmd_seq").toInt(-1);
        const int recordId = m_seqToRecord.take(cmdSeq);
        if (recordId > 0) {
            m_db->updateFeedingRecordStatus(recordId, "已完成");
            m_feeding->refreshRecords();
        }
        addDashboardEvent("info", QString("投喂完成 %1g，余粮 %2%")
                          .arg(amount).arg(payload.value("food_level").toDouble()));
        statusBar()->showMessage("投喂完成 " + QString::number(amount) + "g", 4000);
    } else {
        addDashboardEvent("info", event);
    }
}

void MainWindow::onResponse(const QJsonObject &obj)
{
    QString command = obj.value("command").toString();
    QJsonObject payload = obj.value("payload").toObject();
    QString result = payload.value("result").toString();
    QString message = payload.value("message").toString();
    const int cmdSeq = obj.value("cmd_seq").toInt(-1);
    if (command == "feed" && result == "ok") {
        const int recordId = m_seqToRecord.value(cmdSeq, -1);
        if (recordId > 0) {
            m_db->updateFeedingRecordStatus(recordId, "设备已响应");
            m_feeding->refreshRecords();
        }
    }
    statusBar()->showMessage(QString("[应答] %1: %2").arg(command, message), 4000);
}

void MainWindow::onDeviceConnected(const QString &deviceId, const QString &addr)
{
    m_dashboard->setConnectionState(true, "设备在线: " + deviceId);
    addDashboardEvent("info", QString("设备 %1 已接入 (%2)").arg(deviceId, addr));
    statusBar()->showMessage("设备接入: " + deviceId);
}

void MainWindow::onDeviceDisconnected(const QString &deviceId)
{
    m_dashboard->setConnectionState(false, "设备离线");
    addDashboardEvent("warn", QString("设备 %1 已断开").arg(deviceId));
    statusBar()->showMessage("设备已断开");
}

void MainWindow::onDeviceOffline(const QString &deviceId)
{
    m_dashboard->setConnectionState(false, "设备离线（心跳超时）");
    addDashboardEvent("error", QString("设备 %1 心跳超时，判定离线").arg(deviceId));
}

void MainWindow::onCommandTimeout(int seq, const QString &command)
{
    const int recordId = m_seqToRecord.take(seq);
    if (command == "feed" && recordId > 0) {
        m_db->updateFeedingRecordStatus(recordId, "超时");
        m_feeding->refreshRecords();
    }
    addDashboardEvent("error", "命令「" + command + "」应答超时");
}

void MainWindow::manualFeed(int petId, const QString &petName, int amount,
                            const QString &source, bool silent)
{
    if (!m_link->isDeviceConnected()) {
        if (!silent)
            QMessageBox::warning(this, "提示", "喂食器设备未连接，无法下发投喂命令。\n请先启动设备模拟器。");
        return;
    }
    const int recordId = m_db->addFeedingRecord(petId, petName, amount, source, "已发送");
    QJsonObject params;
    params.insert("amount", amount);
    const int seq = m_link->sendCommand("feed", params);
    if (seq > 0)
        m_seqToRecord.insert(seq, recordId);
    else
        m_db->updateFeedingRecordStatus(recordId, "发送失败");
    m_feeding->refreshRecords();
    addDashboardEvent("info", QString("已下发投喂命令: %1 %2g").arg(petName).arg(amount));
    updateStatistics();
}

void MainWindow::checkThresholds(const QJsonObject &payload)
{
    double temp = payload.value("temperature").toDouble();
    double food = payload.value("food_level").toDouble();
    double water = payload.value("water_level").toDouble();
    double th = m_thresholds.value("temp_high").toDouble();
    double tl = m_thresholds.value("temp_low").toDouble();
    double fl = m_thresholds.value("food_low").toDouble();
    double wl = m_thresholds.value("water_low").toDouble();

    if (temp > th && !m_tempHighActive) {
        m_tempHighActive = true;
        m_db->addEvent("warn", "温度过高", QString("温度 %1°C 超过上限 %2°C").arg(temp).arg(th));
        addDashboardEvent("warn", QString("温度过高 %1°C").arg(temp));
    } else if (temp < th - 0.5) {
        m_tempHighActive = false;
    }

    if (temp < tl && !m_tempLowActive) {
        m_tempLowActive = true;
        m_db->addEvent("warn", "温度过低", QString("温度 %1°C 低于下限 %2°C").arg(temp).arg(tl));
        addDashboardEvent("warn", QString("温度过低 %1°C").arg(temp));
    } else if (temp > tl + 0.5) {
        m_tempLowActive = false;
    }

    if (food < fl && !m_foodLowActive) {
        m_foodLowActive = true;
        m_db->addEvent("warn", "余粮不足", QString("余粮 %1% 低于下限 %2%").arg(food).arg(fl));
        addDashboardEvent("warn", QString("余粮不足 %1%").arg(food));
    } else if (food > fl + 1.0) {
        m_foodLowActive = false;
    }

    if (water < wl && !m_waterLowActive) {
        m_waterLowActive = true;
        m_db->addEvent("warn", "水位不足", QString("水位 %1% 低于下限 %2%").arg(water).arg(wl));
        addDashboardEvent("warn", QString("水位不足 %1%").arg(water));
    } else if (water > wl + 1.0) {
        m_waterLowActive = false;
    }

    m_env->refreshAlarms();
}

void MainWindow::updateStatistics()
{
    int petCount = m_db->pets().size();
    QString today = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    int feedCount = 0, alarmCount = 0;
    const QList<QJsonObject> records = m_db->feedingRecords(500);
    for (const QJsonObject &r : records)
        if (r.value("time").toString().startsWith(today))
            ++feedCount;
    const QList<QJsonObject> events = m_db->events(500);
    for (const QJsonObject &e : events)
        if (e.value("ts").toString().startsWith(today))
            ++alarmCount;
    m_dashboard->setStatistics(petCount, feedCount, alarmCount);
}

void MainWindow::addDashboardEvent(const QString &level, const QString &message)
{
    m_dashboard->addEventLine(level, message);
}

void MainWindow::captureAll(const QString &dir)
{
    QDir().mkpath(dir);
    // 触发一键投喂全部（与首页按钮同一 manualFeed 链路），形成完整"命令下发→应答→投喂完成"证据链
    if (m_link->isDeviceConnected()) {
        const QList<QJsonObject> pets = m_db->pets();
        for (const QJsonObject &pet : pets)
            manualFeed(pet.value("id").toInt(), pet.value("name").toString(), 30, "自动", true);
    }
    // 定时投喂调度验证：注入一条当前时刻的计划并触发一次调度检查
    const QList<QJsonObject> pets2 = m_db->pets();
    if (m_link->isDeviceConnected() && !pets2.isEmpty()) {
        m_db->addPlan(pets2.first().value("id").toInt(),
                      QTime::currentTime().toString("HH:mm"), 30);
        m_feeding->refreshPlans();
        checkFeedingPlans();
    }
    // 多份粮食按队列依次投喂（每份约 3s），等待足够时间保证记录全部流转为"已完成"
    QTimer::singleShot(11000, this, [this, dir]() {
        const QStringList names = {"dashboard", "pets", "feeding", "environment", "log"};
        for (int i = 0; i < m_nav->count(); ++i) {
            m_nav->setCurrentRow(i);
            QCoreApplication::processEvents();
            QWidget *page = m_stack->currentWidget();
            page->grab().save(dir + "/" + names.value(i) + ".png");
        }
        m_nav->setCurrentRow(0);
        QCoreApplication::processEvents();
        grab().save(dir + "/main.png");
        statusBar()->showMessage("截图完成");
        QTimer::singleShot(400, this, &QWidget::close);
    });
}
