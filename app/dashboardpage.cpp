#include "dashboardpage.h"

#include <QLabel>
#include <QProgressBar>
#include <QListWidget>
#include <QPushButton>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QDateTime>

static QFrame *makeCard(const QString &title, QWidget *body, QWidget *parent = nullptr)
{
    QFrame *frame = new QFrame(parent);
    frame->setFrameShape(QFrame::StyledPanel);
    frame->setStyleSheet("QFrame { background: #ffffff; border: 1px solid #dcdcdc;"
                         " border-radius: 6px; }");
    QVBoxLayout *lay = new QVBoxLayout(frame);
    QLabel *t = new QLabel(title, frame);
    t->setStyleSheet("font-weight:bold; color:#555555; border:none; background:transparent;");
    lay->addWidget(t);
    lay->addWidget(body);
    return frame;
}

DashboardPage::DashboardPage(QWidget *parent) : QWidget(parent)
{
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(12);

    // 连接状态栏
    QFrame *connFrame = new QFrame(this);
    connFrame->setFrameShape(QFrame::StyledPanel);
    connFrame->setStyleSheet("QFrame { background:#f5f7fa; border:1px solid #dcdcdc; border-radius:6px; }");
    QHBoxLayout *connLay = new QHBoxLayout(connFrame);
    m_connDot = new QLabel(connFrame);
    m_connDot->setFixedSize(14, 14);
    m_connInfo = new QLabel("等待设备接入...", connFrame);
    m_connInfo->setStyleSheet("font-weight:bold; border:none; background:transparent;");
    m_heartbeat = new QLabel("最后心跳: --", connFrame);
    m_heartbeat->setStyleSheet("color:#888888; border:none; background:transparent;");
    connLay->addWidget(m_connDot);
    connLay->addWidget(m_connInfo);
    connLay->addStretch();
    connLay->addWidget(m_heartbeat);
    root->addWidget(connFrame);

    // 指标卡片区
    QGridLayout *grid = new QGridLayout;
    grid->setSpacing(12);

    QWidget *tempBody = new QWidget;
    QVBoxLayout *tb = new QVBoxLayout(tempBody);
    tb->setContentsMargins(0, 0, 0, 0);
    m_tempValue = new QLabel("-- °C", tempBody);
    m_tempValue->setStyleSheet("font-size:26px; font-weight:bold; color:#1976d2; border:none;");
    tb->addWidget(m_tempValue);
    tb->addWidget(new QLabel("实时温度", tempBody));
    grid->addWidget(makeCard("温度", tempBody), 0, 0);

    QWidget *humBody = new QWidget;
    QVBoxLayout *hb = new QVBoxLayout(humBody);
    hb->setContentsMargins(0, 0, 0, 0);
    m_humValue = new QLabel("-- %", humBody);
    m_humValue->setStyleSheet("font-size:26px; font-weight:bold; color:#00838f; border:none;");
    hb->addWidget(m_humValue);
    hb->addWidget(new QLabel("实时湿度", humBody));
    grid->addWidget(makeCard("湿度", humBody), 0, 1);

    QWidget *foodBody = new QWidget;
    QVBoxLayout *fb = new QVBoxLayout(foodBody);
    fb->setContentsMargins(0, 0, 0, 0);
    m_foodValue = new QLabel("-- %", foodBody);
    m_foodValue->setStyleSheet("font-size:20px; font-weight:bold; color:#2e7d32; border:none;");
    m_foodBar = new QProgressBar(foodBody);
    m_foodBar->setRange(0, 100);
    m_foodBar->setValue(0);
    m_foodBar->setTextVisible(true);
    m_foodBar->setStyleSheet("QProgressBar { border:1px solid #ccc; border-radius:4px; text-align:center; }"
                             "QProgressBar::chunk { background:#43a047; }");
    fb->addWidget(m_foodValue);
    fb->addWidget(m_foodBar);
    grid->addWidget(makeCard("余粮", foodBody), 0, 2);

    QWidget *waterBody = new QWidget;
    QVBoxLayout *wb = new QVBoxLayout(waterBody);
    wb->setContentsMargins(0, 0, 0, 0);
    m_waterValue = new QLabel("-- %", waterBody);
    m_waterValue->setStyleSheet("font-size:20px; font-weight:bold; color:#1565c0; border:none;");
    m_waterBar = new QProgressBar(waterBody);
    m_waterBar->setRange(0, 100);
    m_waterBar->setValue(0);
    m_waterBar->setTextVisible(true);
    m_waterBar->setStyleSheet("QProgressBar { border:1px solid #ccc; border-radius:4px; text-align:center; }"
                              "QProgressBar::chunk { background:#1e88e5; }");
    wb->addWidget(m_waterValue);
    wb->addWidget(m_waterBar);
    grid->addWidget(makeCard("饮水水位", waterBody), 0, 3);

    root->addLayout(grid);

    // 一键投喂 + 统计
    QFrame *actionFrame = new QFrame(this);
    QHBoxLayout *actionLay = new QHBoxLayout(actionFrame);
    actionLay->setContentsMargins(0, 0, 0, 0);
    QPushButton *feedBtn = new QPushButton("一键投喂 30g", actionFrame);
    feedBtn->setMinimumHeight(40);
    feedBtn->setStyleSheet("QPushButton { background:#ef6c00; color:white; font-weight:bold;"
                           " border-radius:6px; padding:0 24px; }"
                           "QPushButton:hover { background:#f57c00; }");
    connect(feedBtn, &QPushButton::clicked, this, [this]() { emit quickFeed(30); });
    m_statLabel = new QLabel("宠物 0 只 · 今日投喂 0 次 · 告警 0 条", actionFrame);
    m_statLabel->setStyleSheet("color:#555555;");
    actionLay->addWidget(feedBtn);
    actionLay->addSpacing(16);
    actionLay->addWidget(m_statLabel);
    actionLay->addStretch();
    root->addWidget(actionFrame);

    // 最近事件
    QGroupBox *evBox = new QGroupBox("最近事件", this);
    QVBoxLayout *evLay = new QVBoxLayout(evBox);
    m_events = new QListWidget(evBox);
    m_events->setAlternatingRowColors(true);
    evLay->addWidget(m_events);
    root->addWidget(evBox, 1);

    setConnectionState(false, "等待设备接入...");
}

void DashboardPage::updateTelemetry(const QJsonObject &p)
{
    double temp = p.value("temperature").toDouble();
    double hum = p.value("humidity").toDouble();
    double food = p.value("food_level").toDouble();
    double water = p.value("water_level").toDouble();
    bool feeding = p.value("feeding").toBool();

    m_tempValue->setText(QString::number(temp, 'f', 1) + " °C");
    m_humValue->setText(QString::number(hum, 'f', 1) + " %");
    m_foodValue->setText(QString::number(food, 'f', 1) + " %" + (feeding ? "  (投喂中)" : ""));
    m_waterValue->setText(QString::number(water, 'f', 1) + " %");
    m_foodBar->setValue(static_cast<int>(food));
    m_waterBar->setValue(static_cast<int>(water));

    // 简单颜色提示
    m_tempValue->setStyleSheet(QString("font-size:26px; font-weight:bold; border:none; color:%1;")
                               .arg((temp < 18 || temp > 30) ? "#d32f2f" : "#1976d2"));
    m_humValue->setStyleSheet(QString("font-size:26px; font-weight:bold; border:none; color:%1;")
                              .arg((hum < 30 || hum > 70) ? "#d32f2f" : "#00838f"));
    m_foodBar->setStyleSheet(QString("QProgressBar { border:1px solid #ccc; border-radius:4px; text-align:center; }"
                                     "QProgressBar::chunk { background:%1; }")
                             .arg(food < 20 ? "#e53935" : "#43a047"));
    m_waterBar->setStyleSheet(QString("QProgressBar { border:1px solid #ccc; border-radius:4px; text-align:center; }"
                                      "QProgressBar::chunk { background:%1; }")
                              .arg(water < 20 ? "#e53935" : "#1e88e5"));
}

void DashboardPage::setConnectionState(bool connected, const QString &info)
{
    m_connDot->setStyleSheet(QString("background:%1; border-radius:7px;")
                             .arg(connected ? "#43a047" : "#e53935"));
    m_connInfo->setText(info);
}

void DashboardPage::setLastHeartbeat(const QDateTime &dt)
{
    m_heartbeat->setText("最后心跳: " + (dt.isValid() ? dt.toString("HH:mm:ss") : "--"));
}

void DashboardPage::addEventLine(const QString &level, const QString &message)
{
    QString icon = (level == "error") ? "✖" : (level == "warn") ? "⚠" : "ℹ";
    m_events->insertItem(0, QString("[%1] %2  %3")
                         .arg(QDateTime::currentDateTime().toString("HH:mm:ss"), icon, message));
    while (m_events->count() > 60)
        m_events->takeItem(m_events->count() - 1);
}

void DashboardPage::setStatistics(int petCount, int todayFeedCount, int alarmCount)
{
    m_statLabel->setText(QString("宠物 %1 只 · 今日投喂 %2 次 · 告警 %3 条")
                         .arg(petCount).arg(todayFeedCount).arg(alarmCount));
}
