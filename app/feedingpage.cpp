#include "feedingpage.h"

#include "databasemanager.h"
#include "petmodels.h"

#include <QTableView>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QHeaderView>
#include <QGroupBox>
#include <QInputDialog>
#include <QMessageBox>
#include <QTimeEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QJsonObject>
#include <QDateTime>

FeedingPage::FeedingPage(DatabaseManager *db, QWidget *parent) : QWidget(parent), m_db(db)
{
    m_planModel = new TableModel({"ID", "宠物", "时间", "份量(g)", "状态"},
                                 {"id", "pet_name", "time", "amount", "enabled"}, this);
    // 计划状态显示为文字而非 0/1
    m_planModel->setFormatter("enabled", [](const QJsonValue &v) {
        return v.toInt() == 1 ? QStringLiteral("已启用") : QStringLiteral("已停用");
    });
    m_recordModel = new TableModel({"ID", "宠物", "份量(g)", "来源", "状态", "时间"},
                                   {"id", "pet_name", "amount", "source", "status", "time"}, this);
    // 时间列显示短格式，避免截断
    m_recordModel->setFormatter("time", [](const QJsonValue &v) {
        const QDateTime dt = QDateTime::fromString(v.toString(), "yyyy-MM-dd HH:mm:ss");
        return dt.isValid() ? dt.toString("MM-dd HH:mm") : v.toString();
    });

    // 左侧：喂食计划
    m_planView = new QTableView(this);
    m_planView->setModel(m_planModel);
    m_planView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_planView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_planView->setAlternatingRowColors(true);
    m_planView->horizontalHeader()->setStretchLastSection(false);
    m_planView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_planView->verticalHeader()->setVisible(false);
    m_planView->verticalHeader()->setDefaultSectionSize(32);

    QPushButton *addPlanBtn = new QPushButton("新增计划", this);
    QPushButton *toggleBtn = new QPushButton("启用/停用", this);
    QPushButton *delPlanBtn = new QPushButton("删除计划", this);
    connect(addPlanBtn, &QPushButton::clicked, this, &FeedingPage::addPlan);
    connect(toggleBtn, &QPushButton::clicked, this, &FeedingPage::togglePlan);
    connect(delPlanBtn, &QPushButton::clicked, this, &FeedingPage::removePlan);

    QGroupBox *planBox = new QGroupBox("喂食计划", this);
    QVBoxLayout *planLay = new QVBoxLayout(planBox);
    QHBoxLayout *planBtns = new QHBoxLayout;
    planBtns->addWidget(addPlanBtn);
    planBtns->addWidget(toggleBtn);
    planBtns->addWidget(delPlanBtn);
    planBtns->addStretch();
    planLay->addLayout(planBtns);
    planLay->addWidget(m_planView);

    // 右侧：手动投喂 + 余量 + 投喂记录
    QGroupBox *feedBox = new QGroupBox("手动投喂", this);
    QFormLayout *feedForm = new QFormLayout(feedBox);
    m_petCombo = new QComboBox(feedBox);
    m_amountSpin = new QSpinBox(feedBox);
    m_amountSpin->setRange(5, 200);
    m_amountSpin->setValue(30);
    m_amountSpin->setSuffix(" g");
    QPushButton *feedBtn = new QPushButton("立即投喂", feedBox);
    feedBtn->setStyleSheet("QPushButton { background:#EF6C00; color:white; font-weight:bold;"
                           " font-size:15px; border-radius:8px; padding:10px 20px; }"
                           "QPushButton:hover { background:#F57C00; }");
    connect(feedBtn, &QPushButton::clicked, this, [this]() {
        int petId = m_petCombo->currentData().toInt();
        QString petName = m_petCombo->currentText();
        emit feedRequested(petId, petName, m_amountSpin->value());
    });
    feedForm->addRow("选择宠物", m_petCombo);
    feedForm->addRow("投喂份量", m_amountSpin);
    feedForm->addRow("", feedBtn);

    QGroupBox *levelBox = new QGroupBox("设备余量", this);
    QFormLayout *levelForm = new QFormLayout(levelBox);
    m_foodValue = new QLabel("-- %", levelBox);
    m_foodValue->setStyleSheet("font-size:17px; font-weight:bold; color:#2E7D32;");
    m_waterValue = new QLabel("-- %", levelBox);
    m_waterValue->setStyleSheet("font-size:17px; font-weight:bold; color:#1565C0;");
    m_foodBar = new QProgressBar(levelBox); m_foodBar->setRange(0, 100);
    m_waterBar = new QProgressBar(levelBox); m_waterBar->setRange(0, 100);
    levelForm->addRow("余粮", m_foodValue);
    levelForm->addRow("", m_foodBar);
    levelForm->addRow("水位", m_waterValue);
    levelForm->addRow("", m_waterBar);

    m_recordView = new QTableView(this);
    m_recordView->setModel(m_recordModel);
    m_recordView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recordView->setAlternatingRowColors(true);
    // 时间列按内容自适应宽度，其余列拉伸，避免时间显示不全
    m_recordView->horizontalHeader()->setStretchLastSection(false);
    m_recordView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_recordView->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_recordView->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_recordView->setColumnHidden(0, true); // 隐藏次要的 ID 列
    m_recordView->verticalHeader()->setVisible(false);
    m_recordView->verticalHeader()->setDefaultSectionSize(32);
    QGroupBox *recordBox = new QGroupBox("投喂记录", this);
    QVBoxLayout *recordLay = new QVBoxLayout(recordBox);
    recordLay->addWidget(m_recordView);

    QWidget *right = new QWidget(this);
    QVBoxLayout *rightLay = new QVBoxLayout(right);
    rightLay->addWidget(feedBox);
    rightLay->addWidget(levelBox);
    rightLay->addWidget(recordBox, 1);

    QHBoxLayout *lay = new QHBoxLayout(this);
    lay->addWidget(planBox, 1);
    lay->addWidget(right, 1);
}

void FeedingPage::refresh()
{
    refreshPlans();
    refreshRecords();
    // 宠物下拉
    m_petCombo->clear();
    const QList<QJsonObject> pets = m_db->petNames();
    for (const QJsonObject &p : pets)
        m_petCombo->addItem(p.value("name").toString(), p.value("id").toInt());
}

void FeedingPage::updateTelemetry(const QJsonObject &p)
{
    double food = p.value("food_level").toDouble();
    double water = p.value("water_level").toDouble();
    m_foodValue->setText(QString::number(food, 'f', 1) + " %");
    m_waterValue->setText(QString::number(water, 'f', 1) + " %");
    m_foodBar->setValue(static_cast<int>(food));
    m_waterBar->setValue(static_cast<int>(water));
}

void FeedingPage::refreshRecords()
{
    m_recordModel->setRows(m_db->feedingRecords(200));
}

void FeedingPage::refreshPlans()
{
    m_planModel->setRows(m_db->plans());
}

void FeedingPage::addPlan()
{
    QDialog dlg(this);
    dlg.setWindowTitle("新增喂食计划");
    dlg.setMinimumWidth(360);
    QFormLayout *form = new QFormLayout(&dlg);
    QComboBox *pet = new QComboBox(&dlg);
    const QList<QJsonObject> pets = m_db->petNames();
    for (const QJsonObject &p : pets)
        pet->addItem(p.value("name").toString(), p.value("id").toInt());
    QTimeEdit *time = new QTimeEdit(QTime(8, 0), &dlg);
    time->setDisplayFormat("HH:mm");
    QSpinBox *amount = new QSpinBox(&dlg);
    amount->setRange(5, 200);
    amount->setValue(30);
    amount->setSuffix(" g");
    form->addRow("宠物", pet);
    form->addRow("时间", time);
    form->addRow("份量", amount);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(box);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        m_db->addPlan(pet->currentData().toInt(), time->time().toString("HH:mm"), amount->value());
        refreshPlans();
    }
}

void FeedingPage::removePlan()
{
    QModelIndex idx = m_planView->currentIndex();
    if (!idx.isValid()) {
        QMessageBox::information(this, "提示", "请先选择要删除的计划。");
        return;
    }
    QJsonObject row = m_planModel->rowAt(idx.row());
    m_db->removePlan(row.value("id").toInt());
    refreshPlans();
}

void FeedingPage::togglePlan()
{
    QModelIndex idx = m_planView->currentIndex();
    if (!idx.isValid()) {
        QMessageBox::information(this, "提示", "请先选择一个计划。");
        return;
    }
    QJsonObject row = m_planModel->rowAt(idx.row());
    bool cur = row.value("enabled").toInt() == 1;
    m_db->setPlanEnabled(row.value("id").toInt(), !cur);
    refreshPlans();
}
