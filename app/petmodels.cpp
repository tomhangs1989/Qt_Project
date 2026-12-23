#include "petmodels.h"

#include <QColor>
#include <QBrush>

TableModel::TableModel(const QStringList &headers, const QStringList &keys, QObject *parent)
    : QAbstractTableModel(parent), m_headers(headers), m_keys(keys)
{
}

void TableModel::setRows(const QList<QJsonObject> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void TableModel::setFormatter(const QString &key, const Formatter &fn)
{
    m_formatters.insert(key, fn);
}

QJsonObject TableModel::rowAt(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return QJsonObject();
    return m_rows.at(row);
}

int TableModel::findRowById(int id) const
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (m_rows.at(i).value("id").toInt() == id)
            return i;
    return -1;
}

int TableModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_rows.size();
}

int TableModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_headers.size();
}

QVariant TableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    if (role == Qt::DisplayRole) {
        const QString key = m_keys.value(index.column());
        const QJsonObject row = m_rows.at(index.row());
        const QJsonValue v = row.value(key);
        const auto it = m_formatters.find(key);
        if (it != m_formatters.end())
            return it.value()(v);
        if (v.isDouble())
            return v.toDouble();
        return v.toVariant();
    }
    if (role == Qt::TextAlignmentRole)
        return int(Qt::AlignVCenter | Qt::AlignLeft);
    if (role == Qt::BackgroundRole) {
        // 状态列高亮（status / enabled / level）
        const QString key = m_keys.value(index.column());
        if (key == "status") {
            const QString s = m_rows.at(index.row()).value(key).toString();
            if (s == "已完成") return QBrush(QColor(232, 245, 233));
            if (s == "设备已响应") return QBrush(QColor(232, 240, 254));
            if (s == "已发送") return QBrush(QColor(255, 248, 225));
            if (s.contains("失败") || s.contains("超时")) return QBrush(QColor(253, 237, 237));
        }
        if (key == "level") {
            const QString s = m_rows.at(index.row()).value(key).toString();
            if (s == "error") return QBrush(QColor(253, 237, 237));
            if (s == "warn") return QBrush(QColor(255, 248, 225));
        }
        if (key == "enabled") {
            bool en = m_rows.at(index.row()).value(key).toInt() == 1;
            if (en) return QBrush(QColor(232, 245, 233));
        }
    }
    return QVariant();
}

QVariant TableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();
    if (orientation == Qt::Horizontal)
        return m_headers.value(section);
    return section + 1;
}
