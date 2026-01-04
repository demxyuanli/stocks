#include "StockSearchModel.h"
#include <QCheckBox>

StockSearchModel::StockSearchModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int StockSearchModel::rowCount(const QModelIndex &parent) const {
    Q_UNUSED(parent)
    return stocks_.size();
}

int StockSearchModel::columnCount(const QModelIndex &parent) const {
    Q_UNUSED(parent)
    return 4;  // 选择框, 代码, 名称, 市场
}

QVariant StockSearchModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= stocks_.size()) {
        return QVariant();
    }

    const StockInfo& stock = stocks_[index.row()];

    if (index.column() == 0) {  // 选择框列
        if (role == Qt::CheckStateRole) {
            return selectedRows_.contains(index.row()) ? Qt::Checked : Qt::Unchecked;
        }
        return QVariant();
    }

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case 1:  // 代码
            return stock.code;
        case 2:  // 名称
            return stock.name;
        case 3:  // 市场
            return stock.market;
        default:
            return QVariant();
        }
    }

    // 用于completer匹配的角色（代码和名称的组合）
    if (role == Qt::EditRole || role == Qt::DisplayRole) {
        if (index.column() == 1) {
            // 返回代码和名称的组合，用于匹配
            return QString("%1 %2").arg(stock.code, stock.name);
        }
    }

    if (role == Qt::TextAlignmentRole && index.column() != 0) {
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    }

    return QVariant();
}

QVariant StockSearchModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QVariant();
    }

    switch (section) {
    case 0:
        return "";
    case 1:
        return "代码";
    case 2:
        return "名称";
    case 3:
        return "市场";
    default:
        return QVariant();
    }
}

Qt::ItemFlags StockSearchModel::flags(const QModelIndex &index) const {
    Qt::ItemFlags flags = QAbstractTableModel::flags(index);
    
    if (index.column() == 0) {
        flags |= Qt::ItemIsUserCheckable | Qt::ItemIsEnabled;
    }
    
    return flags;
}

bool StockSearchModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() >= stocks_.size()) {
        return false;
    }

    if (index.column() == 0 && role == Qt::CheckStateRole) {
        Qt::CheckState checkState = static_cast<Qt::CheckState>(value.toInt());
        if (checkState == Qt::Checked) {
            selectedRows_.insert(index.row());
        } else {
            selectedRows_.remove(index.row());
        }
        emit dataChanged(index, index, {Qt::CheckStateRole});
        return true;
    }

    return false;
}

void StockSearchModel::setStocks(const QVector<StockInfo>& stocks) {
    beginResetModel();
    stocks_ = stocks;
    selectedRows_.clear();
    endResetModel();
}

QVector<StockInfo> StockSearchModel::getSelectedStocks() const {
    QVector<StockInfo> selected;
    for (int row : selectedRows_) {
        if (row >= 0 && row < stocks_.size()) {
            selected.append(stocks_[row]);
        }
    }
    return selected;
}

StockInfo StockSearchModel::getStockAt(int row) const {
    if (row >= 0 && row < stocks_.size()) {
        return stocks_[row];
    }
    return StockInfo();
}

QString StockSearchModel::getDisplayText(int row) const {
    if (row >= 0 && row < stocks_.size()) {
        const StockInfo& stock = stocks_[row];
        return QString("%1 - %2").arg(stock.code, stock.name);
    }
    return QString();
}

