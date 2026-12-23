#ifndef FEEDINGPAGE_H
#define FEEDINGPAGE_H

#include <QWidget>
#include <QJsonObject>

class DatabaseManager;
class TableModel;
class QTableView;
class QComboBox;
class QSpinBox;
class QLabel;
class QProgressBar;

// 喂食控制页：喂食计划、手动投喂（命令下发）、余量显示、投喂记录
class FeedingPage : public QWidget
{
    Q_OBJECT
public:
    explicit FeedingPage(DatabaseManager *db, QWidget *parent = nullptr);

    void refresh();
    void updateTelemetry(const QJsonObject &payload);
    void refreshRecords();
    void refreshPlans();

signals:
    void feedRequested(int petId, const QString &petName, int amount);

private:
    void addPlan();
    void removePlan();
    void togglePlan();

    DatabaseManager *m_db;
    TableModel *m_planModel;
    TableModel *m_recordModel;
    QTableView *m_planView;
    QTableView *m_recordView;
    QComboBox *m_petCombo;
    QSpinBox *m_amountSpin;
    QLabel *m_foodValue;
    QLabel *m_waterValue;
    QProgressBar *m_foodBar;
    QProgressBar *m_waterBar;
};

#endif // FEEDINGPAGE_H
