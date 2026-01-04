#pragma once

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QVector>
#include <QDateTime>
#include <QDir>
#include "StockData.h"

// 数据库连接状态
enum class DatabaseStatus {
    Disconnected,
    Connected,
    Error
};

// 数据库操作结果
struct DatabaseResult {
    bool success;
    QString errorMessage;
    int affectedRows;

    DatabaseResult(bool s = true, const QString& msg = "", int rows = 0)
        : success(s), errorMessage(msg), affectedRows(rows) {}
};

class DatabaseManager : public QObject {
    Q_OBJECT

public:
    static DatabaseManager* instance();
    ~DatabaseManager();

    // 数据库连接管理
    bool connect(const QString& dbPath = "");
    void disconnect();
    DatabaseStatus status() const;
    QString lastError() const;

    // 数据库初始化
    bool initializeDatabase();
    bool upgradeDatabase();
    QString getEmbeddedSchema() const;

    // 股票信息管理
    DatabaseResult addStock(const StockInfo& stock);
    DatabaseResult updateStock(const StockInfo& stock);
    DatabaseResult removeStock(const QString& stockCode);
    QVector<StockInfo> getAllStocks(bool activeOnly = true);
    StockInfo getStockByCode(const QString& code);
    bool stockExists(const QString& code);
    QVector<StockInfo> searchStocks(const QString& keyword, int limit = 50);

    // K线数据管理
    DatabaseResult saveKLineData(int stockId, const QVector<StockKLine>& klineData);
    DatabaseResult saveKLineData(const QString& stockCode, const QVector<StockKLine>& klineData);
    QVector<StockKLine> getKLineData(const QString& stockCode,
                                  const QDateTime& startDate = QDateTime(),
                                  const QDateTime& endDate = QDateTime(),
                                  int limit = -1);
    DatabaseResult clearKLineData(const QString& stockCode);
    QDateTime getLastKLineDate(const QString& stockCode);

    // 分析结果管理
    DatabaseResult saveAnalysisResult(const AnalysisResult& result);
    QVector<AnalysisResult> getAnalysisResults(const QString& stockCode,
                                             const QString& algorithm = "",
                                             int limit = 50);
    DatabaseResult removeAnalysisResults(const QString& stockCode,
                                       const QString& algorithm = "");

    // 配置管理
    QVariant getConfig(const QString& key, const QVariant& defaultValue = QVariant());
    DatabaseResult setConfig(const QString& key, const QVariant& value,
                           const QString& description = "");

    // 同步历史管理
    DatabaseResult recordSyncHistory(int stockId, const QString& syncType,
                                   const QDate& startDate, const QDate& endDate,
                                   int recordsCount, const QString& status = "success",
                                   const QString& errorMessage = "", int durationMs = 0);
    QVector<QVariantMap> getSyncHistory(int limit = 100);

    // 统计信息
    int getStockCount();
    int getTotalKLineRecords();
    QDateTime getLastUpdateTime();

    // 数据库维护
    DatabaseResult vacuum();
    DatabaseResult optimize();

private:
    DatabaseManager(QObject *parent = nullptr);
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    // 数据库路径管理
    QString getDatabasePath() const;
    QString getDefaultDatabasePath() const;

    // 内部辅助方法
    int getStockId(const QString& stockCode);
    bool executeQuery(QSqlQuery& query, const QString& errorContext = "");
    DatabaseResult executeUpdateQuery(const QString& query,
                                    const QVariantList& params = QVariantList(),
                                    const QString& errorContext = "");

    // SQL语句解析辅助方法
    QStringList parseSqlStatements(const QString& sqlText);
    QString removeLeadingComments(const QString& statement);

    // 数据库连接
    QSqlDatabase db_;
    DatabaseStatus status_;
    QString lastError_;
    QString dbPath_;

    // 单例实例
    static DatabaseManager* instance_;
};
