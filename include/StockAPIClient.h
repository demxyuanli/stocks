#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include <QDateTime>
#include "StockData.h"

// API响应状态
enum class APIStatus {
    Success,
    NetworkError,
    ParseError,
    NotFound,
    RateLimited,
    UnknownError
};

// API响应结果
struct APIResponse {
    APIStatus status;
    QString errorMessage;
    QJsonObject data;
    int httpCode;

    APIResponse() : status(APIStatus::UnknownError), httpCode(0) {}
    APIResponse(APIStatus s, const QString& msg = "") : status(s), errorMessage(msg), httpCode(0) {}
};

class StockAPIClient : public QObject {
    Q_OBJECT

public:
    explicit StockAPIClient(QObject *parent = nullptr);
    ~StockAPIClient();

    // 股票搜索 - 根据代码或名称搜索
    void searchStock(const QString& keyword, int limit = 10);
    
    // 获取实时行情
    void getRealtimeQuote(const QString& stockCode);
    
    // 获取历史K线数据
    void getKLineData(const QString& stockCode, 
                     const QDate& startDate = QDate(),
                     const QDate& endDate = QDate(),
                     int period = 0);  // 0: daily, 1: weekly, 2: monthly
    
    // 获取分时数据（当天）
    void getMinuteData(const QString& stockCode);
    
    // 获取股票基本信息
    void getStockInfo(const QString& stockCode);
    
    // 批量获取多个股票的实时行情
    void getBatchRealtimeQuotes(const QStringList& stockCodes);

    // 设置请求超时时间（毫秒）
    void setTimeout(int milliseconds);
    int getTimeout() const;

    // 获取最后错误信息
    QString getLastError() const;

signals:
    // 搜索完成信号
    void searchCompleted(const QVector<StockInfo>& results);
    
    // 实时行情获取完成
    void realtimeQuoteReceived(const QString& stockCode, const QJsonObject& quote);
    
    // K线数据获取完成
    void klineDataReceived(const QString& stockCode, const QVector<StockKLine>& klineData);
    
    // 分时数据获取完成
    void minuteDataReceived(const QString& stockCode, const QVector<StockKLine>& minuteData);
    
    // 股票信息获取完成
    void stockInfoReceived(const QString& stockCode, const StockInfo& info);
    
    // 批量行情获取完成
    void batchQuotesReceived(const QJsonObject& quotes);
    
    // 错误信号
    void errorOccurred(const QString& errorMessage, APIStatus status);

private slots:
    void onSearchFinished();
    void onRealtimeQuoteFinished();
    void onKLineDataFinished();
    void onMinuteDataFinished();
    void onStockInfoFinished();
    void onBatchQuotesFinished();
    void onNetworkError(QNetworkReply::NetworkError error);

private:
    // 网络管理器
    QNetworkAccessManager* networkManager_;
    
    // 当前请求（保留用于向后兼容，但不再用于并发管理）
    QNetworkReply* currentReply_;
    
    // 请求和定时器映射（支持并发请求）
    QMap<QNetworkReply*, QTimer*> replyTimers_;
    
    // 配置
    int timeout_;
    QString lastError_;
    
    // API基础URL
    static const QString SINA_REALTIME_URL;
    static const QString SINA_KLINE_URL;
    static const QString SINA_SEARCH_URL;
    
    // 辅助方法
    QString formatStockCode(const QString& code) const;
    QStringList parseRealtimeData(const QByteArray& data) const;
    QVector<StockKLine> parseKLineData(const QByteArray& data) const;
    QVector<StockInfo> parseSearchResults(const QByteArray& data) const;
    StockInfo parseStockInfo(const QByteArray& data, const QString& code) const;
    
    // 网络请求辅助
    QNetworkRequest createRequest(const QUrl& url) const;
    void handleNetworkError(QNetworkReply* reply, const QString& context);
};


