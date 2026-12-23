#ifndef PETMODELS_H
#define PETMODELS_H

#include <QAbstractTableModel>
#include <QJsonObject>
#include <QList>
#include <QStringList>

// 通用表格模型：以 JSON 行 + 列键组织数据，供 QTableView 使用（Model/View）。
class TableModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    explicit TableModel(const QStringList &headers, const QStringList &keys,
                        QObject *parent = nullptr);

    void setRows(const QList<QJsonObject> &rows);
    QList<QJsonObject> rows() const { return m_rows; }
    QJsonObject rowAt(int row) const;
    int findRowById(int id) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

private:
    QStringList m_headers;
    QStringList m_keys;
    QList<QJsonObject> m_rows;
};

#endif // PETMODELS_H
