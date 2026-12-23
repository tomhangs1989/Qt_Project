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
#include <QPainter>
#include <QPaintEvent>

// 侧边栏顶部标识：手绘爪印 + 应用名（宠物主题）
class PawHeader : public QWidget
{
public:
    explicit PawHeader(QWidget *parent = nullptr) : QWidget(parent) { setFixedHeight(88); }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor(0x5D, 0x40, 0x37));

        const int cx = width() / 2;
        const QColor pawColor(0xF2, 0x9B, 0x4E);
        p.setPen(Qt::NoPen);
        p.setBrush(pawColor);
        p.drawEllipse(QPoint(cx, 44), 22, 15);            // 掌垫
        const QPoint toes[4] = {                           // 四个脚趾
            QPoint(cx - 26, 24), QPoint(cx - 9, 15),
            QPoint(cx + 9, 15),  QPoint(cx + 26, 24)
        };
        for (const QPoint &c : toes)
            p.drawEllipse(c, 7, 8);

        QFont f(QStringLiteral("Microsoft YaHei UI"), 14);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(0xFF, 0xF8, 0xF0));
        p.drawText(QRect(0, 62, width(), 22), Qt::AlignCenter, QStringLiteral("宠物喂养管家"));
    }
};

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
    connect(m_dashboard, &DashboardPage::quickFeed, this, [this](int amount) {
        QList<QJsonObject> pets = m_db->pets();
        if (pets.isEmpty()) {
            QMessageBox::information(this, "提示", "请先在宠物档案中添加宠物。");
            return;
        }
        manualFeed(pets.first().value("id").toInt(), pets.first().value("name").toString(), amount);
    });
    connect(m_feeding, &FeedingPage::feedRequested, this,
            [this](int petId, const QString &petName, int amount) {
                manualFeed(petId, petName, amount);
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
}

void MainWindow::setupUi()
{
    QWidget *central = new QWidget(this);
    QHBoxLayout *lay = new QHBoxLayout(central);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    // 左侧：爪印标识 + 导航（宠物主题棕色系）
    QWidget *side = new QWidget(central);
    side->setFixedWidth(192);
    QVBoxLayout *sideLay = new QVBoxLayout(side);
    sideLay->setContentsMargins(0, 0, 0, 0);
    sideLay->setSpacing(0);
    sideLay->addWidget(new PawHeader(side));

    m_nav = new QListWidget(side);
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

    lay->addWidget(side);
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
        if (m_lastFeedRecordId > 0) {
            m_db->updateFeedingRecordStatus(m_lastFeedRecordId, "已完成");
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
    if (command == "feed" && result == "ok") {
        if (m_lastFeedRecordId > 0) {
            m_db->updateFeedingRecordStatus(m_lastFeedRecordId, "设备已响应");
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
    Q_UNUSED(seq);
    if (command == "feed" && m_lastFeedRecordId > 0) {
        m_db->updateFeedingRecordStatus(m_lastFeedRecordId, "超时");
        m_feeding->refreshRecords();
    }
    addDashboardEvent("error", "命令「" + command + "」应答超时");
}

void MainWindow::manualFeed(int petId, const QString &petName, int amount, bool silent)
{
    if (!m_link->isDeviceConnected()) {
        if (!silent)
            QMessageBox::warning(this, "提示", "喂食器设备未连接，无法下发投喂命令。\n请先启动设备模拟器。");
        return;
    }
    int recordId = m_db->addFeedingRecord(petId, petName, amount, "手动", "已发送");
    m_lastFeedRecordId = recordId;
    QJsonObject params;
    params.insert("amount", amount);
    m_link->sendCommand("feed", params);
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
    // 触发一次投喂，形成完整“命令下发→应答→投喂完成”证据链
    if (m_link->isDeviceConnected()) {
        QList<QJsonObject> pets = m_db->pets();
        if (!pets.isEmpty())
            manualFeed(pets.first().value("id").toInt(), pets.first().value("name").toString(), 30, true);
    }
    QTimer::singleShot(4000, this, [this, dir]() {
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
