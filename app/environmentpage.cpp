#include "environmentpage.h"

#include "databasemanager.h"
#include "petmodels.h"

#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QDateTimeAxis>
#include <QtCharts/QValueAxis>
#include <QLabel>
#include <QTableView>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QHeaderView>
#include <QMessageBox>

QT_CHARTS_USE_NAMESPACE

EnvironmentPage::EnvironmentPage(DatabaseManager *db, QWidget *parent) : QWidget(parent), m_db(db)
{
    // 实时值
    m_tempValue = new QLabel("-- °C", this);
    m_tempValue->setStyleSheet("font-size:28px; font-weight:bold; color:#E67E22;");
    m_humValue = new QLabel("-- %", this);
    m_humValue->setStyleSheet("font-size:28px; font-weight:bold; color:#00897B;");

    QGroupBox *liveBox = new QGroupBox("当前环境", this);
    QHBoxLayout *liveLay = new QHBoxLayout(liveBox);
    liveLay->addWidget(new QLabel("温度", liveBox));
    liveLay->addWidget(m_tempValue);
    liveLay->addSpacing(30);
    liveLay->addWidget(new QLabel("湿度", liveBox));
    liveLay->addWidget(m_humValue);
    liveLay->addStretch();

    // 历史曲线
    m_chart = new QChart();
    m_tempSeries = new QLineSeries();
    m_tempSeries->setName("温度(°C)");
    m_humSeries = new QLineSeries();
    m_humSeries->setName("湿度(%)");
    m_chart->addSeries(m_tempSeries);
    m_chart->addSeries(m_humSeries);

    m_axisX = new QDateTimeAxis();
    m_axisX->setFormat("HH:mm");
    m_axisX->setTitleText("时间");
    m_axisY = new QValueAxis();
    m_axisY->setTitleText("数值");
    m_axisY->setRange(0, 100);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_tempSeries->attachAxis(m_axisX);
    m_tempSeries->attachAxis(m_axisY);
    m_humSeries->attachAxis(m_axisX);
    m_humSeries->attachAxis(m_axisY);
    m_chart->setTitle("环境历史曲线（近60分钟）");
    m_chart->legend()->setAlignment(Qt::AlignTop);

    m_chartView = new QChartView(m_chart, this);
    m_chartView->setRenderHint(QPainter::Antialiasing);

    // 阈值配置
    QGroupBox *thBox = new QGroupBox("阈值配置", this);
    QFormLayout *thForm = new QFormLayout(thBox);
    m_tempHigh = new QDoubleSpinBox(thBox); m_tempHigh->setRange(-10, 80); m_tempHigh->setValue(30);
    m_tempLow  = new QDoubleSpinBox(thBox); m_tempLow->setRange(-10, 80);  m_tempLow->setValue(15);
    m_humHigh  = new QDoubleSpinBox(thBox); m_humHigh->setRange(0, 100);   m_humHigh->setValue(70);
    m_humLow   = new QDoubleSpinBox(thBox); m_humLow->setRange(0, 100);    m_humLow->setValue(30);
    m_foodLow  = new QDoubleSpinBox(thBox); m_foodLow->setRange(0, 100);   m_foodLow->setValue(20);
    m_waterLow = new QDoubleSpinBox(thBox); m_waterLow->setRange(0, 100);  m_waterLow->setValue(20);
    thForm->addRow("温度上限(°C)", m_tempHigh);
    thForm->addRow("温度下限(°C)", m_tempLow);
    thForm->addRow("湿度上限(%)", m_humHigh);
    thForm->addRow("湿度下限(%)", m_humLow);
    thForm->addRow("余粮下限(%)", m_foodLow);
    thForm->addRow("水位下限(%)", m_waterLow);
    QPushButton *applyBtn = new QPushButton("应用阈值", thBox);
    connect(applyBtn, &QPushButton::clicked, this, &EnvironmentPage::applyThreshold);
    thForm->addRow("", applyBtn);

    // 告警列表
    m_alarmModel = new TableModel({"ID", "时间", "级别", "类型", "内容"},
                                  {"id", "ts", "level", "type", "message"}, this);
    m_alarmModel->setFormatter("ts", [](const QJsonValue &v) {
        const QDateTime dt = QDateTime::fromString(v.toString(), "yyyy-MM-dd HH:mm:ss");
        return dt.isValid() ? dt.toString("MM-dd HH:mm") : v.toString();
    });
    m_alarmModel->setFormatter("level", [](const QJsonValue &v) {
        const QString s = v.toString();
        if (s == "warn") return QStringLiteral("警告");
        if (s == "error") return QStringLiteral("严重");
        return QStringLiteral("提示");
    });
    m_alarmView = new QTableView(this);
    m_alarmView->setModel(m_alarmModel);
    m_alarmView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_alarmView->setAlternatingRowColors(true);
    m_alarmView->horizontalHeader()->setStretchLastSection(false);
    m_alarmView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_alarmView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_alarmView->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_alarmView->setColumnHidden(0, true); // 隐藏 ID 列
    m_alarmView->verticalHeader()->setVisible(false);
    m_alarmView->verticalHeader()->setDefaultSectionSize(32);
    QPushButton *refreshAlarmBtn = new QPushButton("刷新告警", this);
    connect(refreshAlarmBtn, &QPushButton::clicked, this, &EnvironmentPage::refreshAlarms);
    QPushButton *confirmAlarmBtn = new QPushButton("确认告警", this);
    connect(confirmAlarmBtn, &QPushButton::clicked, this, [this]() {
        QModelIndex idx = m_alarmView->currentIndex();
        if (!idx.isValid()) return;
        QJsonObject row = m_alarmModel->rowAt(idx.row());
        m_db->confirmEvent(row.value("id").toInt());
        refreshAlarms();
    });

    QGroupBox *alarmBox = new QGroupBox("告警事件", this);
    QVBoxLayout *alarmLay = new QVBoxLayout(alarmBox);
    QHBoxLayout *alarmBtns = new QHBoxLayout;
    alarmBtns->addWidget(refreshAlarmBtn);
    alarmBtns->addWidget(confirmAlarmBtn);
    alarmBtns->addStretch();
    alarmLay->addLayout(alarmBtns);
    alarmLay->addWidget(m_alarmView);

    // 组装：左侧曲线，右侧阈值+告警
    QWidget *left = new QWidget(this);
    QVBoxLayout *leftLay = new QVBoxLayout(left);
    leftLay->addWidget(liveBox);
    leftLay->addWidget(m_chartView, 1);

    QWidget *right = new QWidget(this);
    QVBoxLayout *rightLay = new QVBoxLayout(right);
    rightLay->addWidget(thBox);
    rightLay->addWidget(alarmBox, 1);

    QHBoxLayout *lay = new QHBoxLayout(this);
    lay->addWidget(left, 3);
    lay->addWidget(right, 2);
}

void EnvironmentPage::loadHistory()
{
    m_tempSeries->clear();
    m_humSeries->clear();
    QDateTime now = QDateTime::currentDateTime();
    QList<QJsonObject> rows = m_db->envHistory(now.addSecs(-3600), now);
    for (const QJsonObject &r : rows) {
        QDateTime ts = QDateTime::fromString(r.value("ts").toString(), "yyyy-MM-dd HH:mm:ss");
        if (!ts.isValid())
            continue;
        m_tempSeries->append(ts.toMSecsSinceEpoch(), r.value("temperature").toDouble());
        m_humSeries->append(ts.toMSecsSinceEpoch(), r.value("humidity").toDouble());
    }
    m_axisX->setRange(now.addSecs(-3600), now);
}

void EnvironmentPage::onTelemetry(const QJsonObject &obj)
{
    QJsonObject p = obj.value("payload").toObject();
    double temp = p.value("temperature").toDouble();
    double hum = p.value("humidity").toDouble();
    m_tempValue->setText(QString::number(temp, 'f', 1) + " °C");
    m_humValue->setText(QString::number(hum, 'f', 1) + " %");

    QDateTime ts = QDateTime::currentDateTime();
    qint64 x = ts.toMSecsSinceEpoch();
    m_tempSeries->append(x, temp);
    m_humSeries->append(x, hum);

    // 裁剪超过 60 分钟的点
    QDateTime from = ts.addSecs(-3600);
    for (QLineSeries *s : {m_tempSeries, m_humSeries}) {
        while (s->count() > 0 && s->at(0).x() < from.toMSecsSinceEpoch())
            s->remove(0);
    }
    m_axisX->setRange(from, ts);
}

void EnvironmentPage::refreshAlarms()
{
    m_alarmModel->setRows(m_db->events(100));
}

QJsonObject EnvironmentPage::currentThresholds() const
{
    QJsonObject p;
    p.insert("temp_high", m_tempHigh->value());
    p.insert("temp_low", m_tempLow->value());
    p.insert("hum_high", m_humHigh->value());
    p.insert("hum_low", m_humLow->value());
    p.insert("food_low", m_foodLow->value());
    p.insert("water_low", m_waterLow->value());
    return p;
}

void EnvironmentPage::applyThreshold()
{
    QJsonObject p = currentThresholds();
    m_db->setConfigValue("temp_high", QString::number(p.value("temp_high").toDouble()));
    m_db->setConfigValue("temp_low", QString::number(p.value("temp_low").toDouble()));
    m_db->setConfigValue("hum_high", QString::number(p.value("hum_high").toDouble()));
    m_db->setConfigValue("hum_low", QString::number(p.value("hum_low").toDouble()));
    m_db->setConfigValue("food_low", QString::number(p.value("food_low").toDouble()));
    m_db->setConfigValue("water_low", QString::number(p.value("water_low").toDouble()));
    emit thresholdApplied(p);
    QMessageBox::information(this, "提示", "阈值已保存，并已下发至设备。");
}
