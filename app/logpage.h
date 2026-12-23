#ifndef LOGPAGE_H
#define LOGPAGE_H

#include <QWidget>

class TableModel;
class QSortFilterProxyModel;
class QTableView;
class QLabel;
class QLineEdit;

// 通信日志页：服务启停控制、消息日志（Model/View + 过滤）
class LogPage : public QWidget
{
    Q_OBJECT
public:
    explicit LogPage(QWidget *parent = nullptr);

    void appendMessage(const QString &direction, const QString &text);
    void setListeningState(bool listening, const QString &info);
    void clearLog();

signals:
    void startServer();
    void stopServer();

private:
    TableModel *m_model;
    QSortFilterProxyModel *m_proxy;
    QTableView *m_view;
    QLabel *m_status;
    QLineEdit *m_filter;
};

#endif // LOGPAGE_H
