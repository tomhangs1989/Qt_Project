#ifndef PETSPAGE_H
#define PETSPAGE_H

#include <QWidget>

class DatabaseManager;
class TableModel;
class QTableView;

// 宠物档案管理页：Model/View 列表 + 增删改
class PetsPage : public QWidget
{
    Q_OBJECT
public:
    explicit PetsPage(DatabaseManager *db, QWidget *parent = nullptr);

    void refresh();
    TableModel *model() const;

signals:
    void petsChanged();

private:
    void addPet();
    void editPet();
    void removePet();

    DatabaseManager *m_db;
    TableModel *m_model;
    QTableView *m_view;
};

#endif // PETSPAGE_H
