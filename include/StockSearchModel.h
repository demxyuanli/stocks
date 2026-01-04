#pragma once

#include <QAbstractTableModel>
#include <QSet>
#include "StockData.h"

class StockSearchModel : public QAbstractTableModel {
    Q_OBJECT

public:
    explicit StockSearchModel(QObject *parent = nullptr);

    // QAbstractItemModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;

    // Custom methods
    void setStocks(const QVector<StockInfo>& stocks);
    QVector<StockInfo> getSelectedStocks() const;
    StockInfo getStockAt(int row) const;
    QString getDisplayText(int row) const;

private:
    QVector<StockInfo> stocks_;
    QSet<int> selectedRows_;
};


