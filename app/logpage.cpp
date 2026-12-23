#include "logpage.h"

#include "petmodels.h"

#include <QTableView>
#include <QSortFilterProxyModel>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QDateTime>
#include <QJsonObject>

LogPage::LogPage(QWidget *parent) : QWidget(parent)
{
    m_model = new TableModel({"时间", "方向", "内容"}, {"time", "dir", "text"}, this);

    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterKeyColumn(2);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);

    m_view = new QTableView(this);
    m_view->setModel(m_proxy);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setAlternatingRowColors(true);
    m_view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_view->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_view->verticalHeader()->setVisible(false);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);

    QPushButton *startBtn = new QPushButton("启动监听", this);
    QPushButton *stopBtn = new QPushButton("停止监听", this);
    QPushButton *clearBtn = new QPushButton("清空日志", this);
    connect(startBtn, &QPushButton::clicked, this, &LogPage::startServer);
    connect(stopBtn, &QPushButton::clicked, this, &LogPage::stopServer);
    connect(clearBtn, &QPushButton::clicked, this, &LogPage::clearLog);

    m_status = new QLabel("服务未启动", this);
    m_status->setStyleSheet("font-weight:bold; color:#888888;");
    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText("过滤内容关键字...");
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) {
        m_proxy->setFilterFixedString(t);
    });

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(startBtn);
    top->addWidget(stopBtn);
    top->addWidget(clearBtn);
    top->addSpacing(16);
    top->addWidget(m_status);
    top->addStretch();
    top->addWidget(m_filter);

    QVBoxLayout *lay = new QVBoxLayout(this);
    lay->addLayout(top);
    lay->addWidget(m_view);
}

void LogPage::appendMessage(const QString &direction, const QString &text)
{
    QList<QJsonObject> rows = m_model->rows();
    QJsonObject o;
    o.insert("time", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    o.insert("dir", direction);
    o.insert("text", text);
    rows.append(o);
    if (rows.size() > 500)
        rows.removeFirst();
    m_model->setRows(rows);
    m_view->scrollToBottom();
}

void LogPage::setListeningState(bool listening, const QString &info)
{
    m_status->setText(info);
    m_status->setStyleSheet(listening ? "font-weight:bold; color:#2e7d32;"
                                       : "font-weight:bold; color:#c62828;");
}

void LogPage::clearLog()
{
    m_model->setRows({});
}
