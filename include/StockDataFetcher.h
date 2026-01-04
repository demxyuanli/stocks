#pragma once

#include <QObject>
#include <QDateTime>
#include <QTimer>
#include <QQueue>
#include "StockAPIClient.h"
#include "StockData.h"
#include "DatabaseManager.h"

// 数据获取策略
enum class FetchStrategy {
    CacheFirst,      // 优先使用缓存，缓存不存在或过期才请求API
    APIFirst,        // 优先使用API，失败才使用缓存
    CacheOnly,       // 仅使用缓存
    APIOnly          // 仅使用API
};

// 数据获取任务
struct FetchTask {
    QString stockCode;
    FetchStrategy strategy;
    QDate startDate;
    QDate endDate;
    int priority;  // 优先级，数字越大优先级越高
    
    FetchTask() : priority(0) {}
    FetchTask(const QString& code, FetchStrategy s = FetchStrategy::CacheFirst, int p = 0)
        : stockCode(code), strategy(s), priority(p) {}
    
    bool operator<(const FetchTask& other) const {
        return priority < other.priority;
    }
};

class StockDataFetcher : public QObject {
    Q_OBJECT

public:
    explicit StockDataFetcher(QObject *parent = nullptr);
    ~StockDataFetcher();

    // 设置数据库管理器
    void setDatabaseManager(DatabaseManager* dbManager);
    
    // 设置API客户端
    void setAPIClient(StockAPIClient* apiClient);

    // 获取股票数据（自动选择缓存或API）
    void fetchStockData(const QString& stockCode, FetchStrategy strategy = FetchStrategy::CacheFirst);
    
    // 获取K线数据
    void fetchKLineData(const QString& stockCode,
                       const QDate& startDate = QDate(),
                       const QDate& endDate = QDate(),
                       FetchStrategy strategy = FetchStrategy::CacheFirst);
    
    // 搜索股票
    void searchStock(const QString& keyword);
    
    // 刷新股票数据（强制从API获取）
    void refreshStockData(const QString& stockCode);
    
    // 获取分时数据（当天）
    void fetchMinuteData(const QString& stockCode);
    
    // 批量刷新
    void refreshMultipleStocks(const QStringList& stockCodes);
    
    // 设置缓存过期时间（天）
    void setCacheExpiryDays(int days);
    int getCacheExpiryDays() const;

    // 检查缓存是否有效
    bool isCacheValid(const QString& stockCode) const;
    QDateTime getCacheLastUpdate(const QString& stockCode) const;

    // 辅助函数
    QString normalizeStockCode(const QString& code) const;

signals:
    // 股票数据获取完成
    void stockDataReady(const QString& stockCode, const StockData& data);
    
    // K线数据获取完成
    void klineDataReady(const QString& stockCode, const QVector<StockKLine>& klineData);
    
    // 分时数据获取完成
    void minuteDataReady(const QString& stockCode, const QVector<StockKLine>& minuteData);
    
    // 搜索完成
    void searchCompleted(const QVector<StockInfo>& results);
    
    // 数据更新完成
    void dataUpdated(const QString& stockCode);
    
    // 错误信号
    void errorOccurred(const QString& errorMessage);
    
    // 进度信号
    void fetchProgress(const QString& stockCode, int current, int total);

private slots:
    void onSearchCompleted(const QVector<StockInfo>& results);
    void onRealtimeQuoteReceived(const QString& stockCode, const QJsonObject& quote);
    void onKLineDataReceived(const QString& stockCode, const QVector<StockKLine>& klineData);
    void onMinuteDataReceived(const QString& stockCode, const QVector<StockKLine>& minuteData);
    void onAPIError(const QString& errorMessage, APIStatus status);
    void processFetchQueue();

private:
    // 组件
    StockAPIClient* apiClient_;
    DatabaseManager* dbManager_;
    
    // 配置
    int cacheExpiryDays_;
    
    // 任务队列
    QQueue<FetchTask> fetchQueue_;
    QTimer* queueTimer_;
    bool isProcessing_;
    
    // 当前任务
    FetchTask currentTask_;
    
    // 辅助方法
    bool loadFromCache(const QString& stockCode, StockData& data);
    void saveToCache(const QString& stockCode, const StockData& data);
    bool shouldUseCache(const QString& stockCode) const;
    void addToQueue(const FetchTask& task);
    void processTask(const FetchTask& task);
    void mergeKLineData(QVector<StockKLine>& existing, const QVector<StockKLine>& newData);
};

