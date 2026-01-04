#include "StockDataFetcher.h"
#include <QDebug>
#include <algorithm>

StockDataFetcher::StockDataFetcher(QObject *parent)
    : QObject(parent)
    , apiClient_(nullptr)
    , dbManager_(nullptr)
    , cacheExpiryDays_(30)
    , isProcessing_(false)
{
    queueTimer_ = new QTimer(this);
    queueTimer_->setSingleShot(true);
    queueTimer_->setInterval(100);  // 100ms延迟处理队列
    connect(queueTimer_, &QTimer::timeout, this, &StockDataFetcher::processFetchQueue);
}

StockDataFetcher::~StockDataFetcher() {
}

void StockDataFetcher::setDatabaseManager(DatabaseManager* dbManager) {
    dbManager_ = dbManager;
}

void StockDataFetcher::setAPIClient(StockAPIClient* apiClient) {
    if (apiClient_) {
        disconnect(apiClient_, nullptr, this, nullptr);
    }
    
    apiClient_ = apiClient;
    
    if (apiClient_) {
        connect(apiClient_, &StockAPIClient::searchCompleted,
                this, &StockDataFetcher::onSearchCompleted);
        connect(apiClient_, &StockAPIClient::realtimeQuoteReceived,
                this, &StockDataFetcher::onRealtimeQuoteReceived);
        connect(apiClient_, &StockAPIClient::klineDataReceived,
                this, &StockDataFetcher::onKLineDataReceived);
        connect(apiClient_, &StockAPIClient::minuteDataReceived,
                this, &StockDataFetcher::onMinuteDataReceived);
        connect(apiClient_, &StockAPIClient::errorOccurred,
                this, &StockDataFetcher::onAPIError);
    }
}

void StockDataFetcher::setCacheExpiryDays(int days) {
    cacheExpiryDays_ = qMax(1, days);
}

int StockDataFetcher::getCacheExpiryDays() const {
    return cacheExpiryDays_;
}

// 规范化股票代码，提取纯数字部分
QString StockDataFetcher::normalizeStockCode(const QString& code) const {
    QString normalized = code;
    // 如果以"sh"或"sz"开头，去掉前缀
    if (normalized.startsWith("sh") || normalized.startsWith("sz")) {
        normalized = normalized.mid(2);
    }
    return normalized;
}

bool StockDataFetcher::isCacheValid(const QString& stockCode) const {
    if (!dbManager_ || stockCode.isEmpty()) {
        return false;
    }
    
    QDateTime lastUpdate = getCacheLastUpdate(stockCode);
    if (!lastUpdate.isValid()) {
        return false;
    }
    
    QDateTime expiryTime = lastUpdate.addDays(cacheExpiryDays_);
    return QDateTime::currentDateTime() < expiryTime;
}

QDateTime StockDataFetcher::getCacheLastUpdate(const QString& stockCode) const {
    if (!dbManager_) {
        return QDateTime();
    }
    
    return dbManager_->getLastKLineDate(stockCode);
}

bool StockDataFetcher::shouldUseCache(const QString& stockCode) const {
    return isCacheValid(stockCode);
}

void StockDataFetcher::fetchStockData(const QString& stockCode, FetchStrategy strategy) {
    if (stockCode.isEmpty()) {
        emit errorOccurred("Stock code cannot be empty");
        return;
    }
    
    FetchTask task(stockCode, strategy);
    addToQueue(task);
}

void StockDataFetcher::fetchKLineData(const QString& stockCode,
                                     const QDate& startDate,
                                     const QDate& endDate,
                                     FetchStrategy strategy) {
    if (stockCode.isEmpty()) {
        emit errorOccurred("Stock code cannot be empty");
        return;
    }
    
    FetchTask task;
    task.stockCode = stockCode;
    task.strategy = strategy;
    task.startDate = startDate;
    task.endDate = endDate;
    
    addToQueue(task);
}

void StockDataFetcher::searchStock(const QString& keyword) {
    if (!apiClient_) {
        emit errorOccurred("API client not set");
        return;
    }
    
    apiClient_->searchStock(keyword);
}

void StockDataFetcher::refreshStockData(const QString& stockCode) {
    fetchStockData(stockCode, FetchStrategy::APIOnly);
}

void StockDataFetcher::fetchMinuteData(const QString& stockCode) {
    if (stockCode.isEmpty()) {
        emit errorOccurred("Stock code cannot be empty");
        return;
    }
    
    if (!apiClient_) {
        emit errorOccurred("API client not set");
        return;
    }
    
    qDebug() << "Fetching minute data for:" << stockCode;
    apiClient_->getMinuteData(stockCode);
}

void StockDataFetcher::refreshMultipleStocks(const QStringList& stockCodes) {
    for (const QString& code : stockCodes) {
        FetchTask task(code, FetchStrategy::APIOnly, 1);  // 低优先级批量任务
        addToQueue(task);
    }
}

void StockDataFetcher::addToQueue(const FetchTask& task) {
    fetchQueue_.enqueue(task);
    
    // 按优先级排序
    QVector<FetchTask> tasks;
    while (!fetchQueue_.isEmpty()) {
        tasks.append(fetchQueue_.dequeue());
    }
    std::sort(tasks.begin(), tasks.end());
    for (const FetchTask& t : tasks) {
        fetchQueue_.enqueue(t);
    }
    
    if (!queueTimer_->isActive()) {
        queueTimer_->start();
    }
}

void StockDataFetcher::processFetchQueue() {
    if (isProcessing_ || fetchQueue_.isEmpty()) {
        return;
    }
    
    FetchTask task = fetchQueue_.dequeue();
    processTask(task);
    
    // 继续处理队列
    if (!fetchQueue_.isEmpty()) {
        queueTimer_->start();
    }
}

void StockDataFetcher::processTask(const FetchTask& task) {
    qDebug() << "Processing fetch task for stock:" << task.stockCode << "strategy:" << static_cast<int>(task.strategy);

    isProcessing_ = true;
    currentTask_ = task;

    if (!apiClient_) {
        qWarning() << "API client not set!";
        emit errorOccurred("API client not set");
        isProcessing_ = false;
        return;
    }

    // 根据策略决定是否使用缓存
    bool useCache = false;
    bool useAPI = false;

    switch (task.strategy) {
        case FetchStrategy::CacheFirst:
            useCache = shouldUseCache(task.stockCode);
            useAPI = !useCache;
            qDebug() << "CacheFirst strategy: useCache=" << useCache << "useAPI=" << useAPI;
            break;
        case FetchStrategy::APIFirst:
            useAPI = true;
            useCache = false;  // API失败时再考虑缓存
            break;
        case FetchStrategy::CacheOnly:
            useCache = true;
            useAPI = false;
            break;
        case FetchStrategy::APIOnly:
            useAPI = true;
            useCache = false;
            break;
    }

    // 尝试从缓存加载
    if (useCache) {
        qDebug() << "Trying to load from cache for:" << task.stockCode;
        StockData data;
        if (loadFromCache(task.stockCode, data)) {
            qDebug() << "Loaded from cache successfully";
            emit stockDataReady(task.stockCode, data);
            isProcessing_ = false;
            return;
        } else {
            qDebug() << "Cache load failed, will try API";
        }
    }

    // 从API获取
    if (useAPI) {
        qDebug() << "Fetching from API for:" << task.stockCode;
        if (task.startDate.isValid() || task.endDate.isValid()) {
            apiClient_->getKLineData(task.stockCode, task.startDate, task.endDate);
        } else {
            // 获取最近一年的数据
            QDate endDate = QDate::currentDate();
            QDate startDate = endDate.addYears(-1);  // 获取一年数据
            qDebug() << "Requesting K-line data from" << startDate.toString() << "to" << endDate.toString() << "(1 year)";
            apiClient_->getKLineData(task.stockCode, startDate, endDate);
        }
    } else {
        // 仅缓存模式但缓存不存在
        qWarning() << "No cache available and API not requested for:" << task.stockCode;
        emit errorOccurred(QString("No cache available for %1").arg(task.stockCode));
        isProcessing_ = false;
    }
}

bool StockDataFetcher::loadFromCache(const QString& stockCode, StockData& data) {
    if (!dbManager_) {
        return false;
    }
    
    // 从数据库加载股票信息
    StockInfo info = dbManager_->getStockByCode(stockCode);
    if (info.code.isEmpty()) {
        return false;
    }
    
    data.setStockInfo(info);
    
    // 从数据库加载K线数据
    QVector<StockKLine> klineData = dbManager_->getKLineData(stockCode);
    if (klineData.isEmpty()) {
        return false;
    }
    
    data.setKLineData(klineData);
    return true;
}

void StockDataFetcher::saveToCache(const QString& stockCode, const StockData& data) {
    if (!dbManager_) {
        return;
    }
    
    // 保存股票信息
    StockInfo info = data.getStockInfo();
    if (info.code.isEmpty()) {
        info.code = stockCode;
    }
    dbManager_->addStock(info);
    
    // 保存K线数据
    QVector<StockKLine> klineData = data.getKLineData();
    if (!klineData.isEmpty()) {
        dbManager_->saveKLineData(stockCode, klineData);
    }
}

void StockDataFetcher::onSearchCompleted(const QVector<StockInfo>& results) {
    emit searchCompleted(results);
}

void StockDataFetcher::onRealtimeQuoteReceived(const QString& stockCode, const QJsonObject& quote) {
    // 实时行情数据，可以更新缓存
    // TODO: 实现实时行情到StockData的转换
    emit dataUpdated(stockCode);
}

void StockDataFetcher::onKLineDataReceived(const QString& stockCode, const QVector<StockKLine>& klineData) {
    QString normalizedCode = normalizeStockCode(stockCode);
    qDebug() << "onKLineDataReceived called for:" << stockCode << "(" << normalizedCode << ") with" << klineData.size() << "records";

    if (klineData.isEmpty()) {
        qWarning() << "No K-line data received for:" << stockCode;
        emit errorOccurred(QString("No K-line data received for %1").arg(normalizedCode));
        isProcessing_ = false;
        return;
    }

    // 加载现有数据（使用规范化后的代码）
    StockData data;
    bool hasCache = loadFromCache(normalizedCode, data);
    
    if (hasCache) {
        // 合并新旧数据
        QVector<StockKLine> existing = data.getKLineData();
        mergeKLineData(existing, klineData);
        data.setKLineData(existing);
    } else {
        // 新数据
        data.setKLineData(klineData);
        
        // 尝试获取股票信息（使用规范化后的代码）
        StockInfo info = dbManager_ ? dbManager_->getStockByCode(normalizedCode) : StockInfo();
        if (info.code.isEmpty()) {
            // 从代码推断基本信息（使用规范化后的代码）
            info.code = normalizedCode;
            if (normalizedCode.startsWith("6")) {
                info.market = "SH";
            } else if (normalizedCode.startsWith("0") || normalizedCode.startsWith("3")) {
                info.market = "SZ";
            }
            info.type = "stock";
            info.isActive = true;
        }
        data.setStockInfo(info);
    }
    
    // 保存到缓存（使用规范化后的代码）
    qDebug() << "Saving data to cache for:" << normalizedCode;
    saveToCache(normalizedCode, data);

    // 发送信号（使用规范化后的代码）
    qDebug() << "Emitting signals for:" << normalizedCode;
    emit klineDataReady(normalizedCode, data.getKLineData());
    emit stockDataReady(normalizedCode, data);
    emit dataUpdated(normalizedCode);

    qDebug() << "Data fetch completed for:" << normalizedCode;
    isProcessing_ = false;
}

void StockDataFetcher::onAPIError(const QString& errorMessage, APIStatus status) {
    // API失败时，如果策略允许，尝试使用缓存
    if (currentTask_.strategy == FetchStrategy::APIFirst || 
        currentTask_.strategy == FetchStrategy::CacheFirst) {
        
        StockData data;
        if (loadFromCache(currentTask_.stockCode, data)) {
            emit stockDataReady(currentTask_.stockCode, data);
            isProcessing_ = false;
            return;
        }
    }
    
    emit errorOccurred(errorMessage);
    isProcessing_ = false;
}

void StockDataFetcher::onMinuteDataReceived(const QString& stockCode, const QVector<StockKLine>& minuteData) {
    QString normalizedCode = normalizeStockCode(stockCode);
    qDebug() << "onMinuteDataReceived called for:" << stockCode << "(" << normalizedCode << ") with" << minuteData.size() << "records";
    
    if (minuteData.isEmpty()) {
        qWarning() << "No minute data received for:" << stockCode;
        emit errorOccurred(QString("No minute data received for %1").arg(normalizedCode));
        return;
    }
    
    // 分时数据直接发送，不保存到数据库（因为每天都会变化）
    emit minuteDataReady(normalizedCode, minuteData);
}

void StockDataFetcher::mergeKLineData(QVector<StockKLine>& existing, const QVector<StockKLine>& newData) {
    // 按时间合并，去除重复
    for (const StockKLine& newKline : newData) {
        auto it = std::find_if(existing.begin(), existing.end(),
                              [newKline](const StockKLine& existing) {
                                  return existing.dateTime == newKline.dateTime;
                              });
        
        if (it != existing.end()) {
            *it = newKline;  // 更新现有数据
        } else {
            existing.append(newKline);  // 添加新数据
        }
    }
    
    // 重新排序
    std::sort(existing.begin(), existing.end(),
              [](const StockKLine& a, const StockKLine& b) {
                  return a.dateTime < b.dateTime;
              });
}

