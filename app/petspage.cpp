#include "petspage.h"

#include "databasemanager.h"
#include "petmodels.h"

#include <QTableView>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QJsonObject>

PetsPage::PetsPage(DatabaseManager *db, QWidget *parent) : QWidget(parent), m_db(db)
{
    m_model = new TableModel({"ID", "名称", "种类", "品种", "年龄", "体重(kg)", "备注"},
                             {"id", "name", "species", "breed", "age", "weight", "note"}, this);

    m_view = new QTableView(this);
    m_view->setModel(m_model);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setAlternatingRowColors(true);
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_view->verticalHeader()->setVisible(false);

    QPushButton *addBtn = new QPushButton("添加宠物", this);
    QPushButton *editBtn = new QPushButton("编辑", this);
    QPushButton *delBtn = new QPushButton("删除", this);
    QPushButton *refreshBtn = new QPushButton("刷新", this);
    connect(addBtn, &QPushButton::clicked, this, &PetsPage::addPet);
    connect(editBtn, &QPushButton::clicked, this, &PetsPage::editPet);
    connect(delBtn, &QPushButton::clicked, this, &PetsPage::removePet);
    connect(refreshBtn, &QPushButton::clicked, this, &PetsPage::refresh);
    connect(m_view, &QTableView::doubleClicked, this, [this](const QModelIndex &) { editPet(); });

    QHBoxLayout *btnLay = new QHBoxLayout;
    btnLay->addWidget(addBtn);
    btnLay->addWidget(editBtn);
    btnLay->addWidget(delBtn);
    btnLay->addWidget(refreshBtn);
    btnLay->addStretch();

    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->addLayout(btnLay);
    lay->addWidget(m_view);
}

void PetsPage::refresh()
{
    m_model->setRows(m_db->pets());
}

TableModel *PetsPage::model() const
{
    return m_model;
}

void PetsPage::addPet()
{
    QDialog dlg(this);
    dlg.setWindowTitle("添加宠物");
    dlg.setMinimumWidth(360);
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *name = new QLineEdit(&dlg);
    QLineEdit *species = new QLineEdit(&dlg);
    QLineEdit *breed = new QLineEdit(&dlg);
    QSpinBox *age = new QSpinBox(&dlg); age->setRange(0, 100);
    QDoubleSpinBox *weight = new QDoubleSpinBox(&dlg); weight->setRange(0.1, 200); weight->setDecimals(2);
    QLineEdit *note = new QLineEdit(&dlg);
    form->addRow("名称*", name);
    form->addRow("种类", species);
    form->addRow("品种", breed);
    form->addRow("年龄", age);
    form->addRow("体重(kg)", weight);
    form->addRow("备注", note);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(box);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted && !name->text().trimmed().isEmpty()) {
        m_db->addPet(name->text().trimmed(), species->text().trimmed(), breed->text().trimmed(),
                     age->value(), weight->value(), note->text().trimmed());
        refresh();
        emit petsChanged();
    }
}

void PetsPage::editPet()
{
    QModelIndex idx = m_view->currentIndex();
    if (!idx.isValid()) {
        QMessageBox::information(this, "提示", "请先选择要编辑的宠物。");
        return;
    }
    QJsonObject row = m_model->rowAt(idx.row());
    int id = row.value("id").toInt();

    QDialog dlg(this);
    dlg.setWindowTitle("编辑宠物");
    dlg.setMinimumWidth(360);
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *name = new QLineEdit(row.value("name").toString(), &dlg);
    QLineEdit *species = new QLineEdit(row.value("species").toString(), &dlg);
    QLineEdit *breed = new QLineEdit(row.value("breed").toString(), &dlg);
    QSpinBox *age = new QSpinBox(&dlg); age->setRange(0, 100); age->setValue(row.value("age").toInt());
    QDoubleSpinBox *weight = new QDoubleSpinBox(&dlg); weight->setRange(0.1, 200); weight->setDecimals(2);
    weight->setValue(row.value("weight").toDouble());
    QLineEdit *note = new QLineEdit(row.value("note").toString(), &dlg);
    form->addRow("名称*", name);
    form->addRow("种类", species);
    form->addRow("品种", breed);
    form->addRow("年龄", age);
    form->addRow("体重(kg)", weight);
    form->addRow("备注", note);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(box);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted && !name->text().trimmed().isEmpty()) {
        m_db->updatePet(id, name->text().trimmed(), species->text().trimmed(), breed->text().trimmed(),
                        age->value(), weight->value(), note->text().trimmed());
        refresh();
        emit petsChanged();
    }
}

void PetsPage::removePet()
{
    QModelIndex idx = m_view->currentIndex();
    if (!idx.isValid()) {
        QMessageBox::information(this, "提示", "请先选择要删除的宠物。");
        return;
    }
    QJsonObject row = m_model->rowAt(idx.row());
    if (QMessageBox::question(this, "确认", "确定删除宠物「" + row.value("name").toString() + "」吗？")
            == QMessageBox::Yes) {
        m_db->removePet(row.value("id").toInt());
        refresh();
        emit petsChanged();
    }
}
