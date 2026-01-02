#include "DatabaseManager.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QSqlRecord>
#include <QSqlField>
#include <QCoreApplication>

// 单例实例
DatabaseManager* DatabaseManager::instance_ = nullptr;

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent), status_(DatabaseStatus::Disconnected), dbPath_("") {
}

DatabaseManager::~DatabaseManager() {
    disconnect();
}

DatabaseManager* DatabaseManager::instance() {
    if (!instance_) {
        instance_ = new DatabaseManager();
    }
    return instance_;
}

QString DatabaseManager::getDatabasePath() const {
    if (!dbPath_.isEmpty()) {
        return dbPath_;
    }
    return getDefaultDatabasePath();
}

QString DatabaseManager::getDefaultDatabasePath() const {
    // 使用exe所在目录下的db文件夹
    QString exeDir = QCoreApplication::applicationDirPath();
    QDir dbDir(exeDir);
    
    // 创建db目录
    if (!dbDir.exists("db")) {
        if (!dbDir.mkdir("db")) {
            qWarning() << "Failed to create db directory:" << dbDir.absoluteFilePath("db");
        }
    }
    dbDir.cd("db");
    
    QString dbPath = dbDir.absoluteFilePath("stock_analysis.db");
    qDebug() << "Database path:" << dbPath;
    
    return dbPath;
}

bool DatabaseManager::connect(const QString& dbPath) {
    qDebug() << "=== Database Connection Start ===";
    
    if (status_ == DatabaseStatus::Connected) {
        qDebug() << "Database already connected";
        return true;
    }

    // 检查SQLite驱动是否可用
    qDebug() << "Checking SQLite driver availability...";
    if (!QSqlDatabase::isDriverAvailable("QSQLITE")) {
        status_ = DatabaseStatus::Error;
        lastError_ = "SQLite driver (QSQLITE) is not available. Please ensure Qt SQL plugins are installed.";
        qWarning() << "ERROR:" << lastError_;
        qDebug() << "Available drivers:" << QSqlDatabase::drivers();
        return false;
    }
    qDebug() << "SQLite driver is available";

    dbPath_ = dbPath.isEmpty() ? getDefaultDatabasePath() : dbPath;
    qDebug() << "Database path:" << dbPath_;

    // 确保目录存在
    QFileInfo dbFile(dbPath_);
    QDir dbDir = dbFile.absoluteDir();
    qDebug() << "Database directory:" << dbDir.absolutePath();
    
    if (!dbDir.exists()) {
        qDebug() << "Creating database directory...";
        if (!dbDir.mkpath(".")) {
            status_ = DatabaseStatus::Error;
            lastError_ = QString("Failed to create database directory: %1").arg(dbDir.absolutePath());
            qWarning() << "ERROR:" << lastError_;
            return false;
        }
        qDebug() << "Database directory created successfully";
    } else {
        qDebug() << "Database directory already exists";
    }

    // 检查数据库文件是否存在
    bool dbExists = QFile::exists(dbPath_);
    qDebug() << "Database file exists:" << (dbExists ? "YES" : "NO");

    // 检查是否已有连接，如果有则先移除
    if (QSqlDatabase::contains("stock_analysis")) {
        qDebug() << "Removing existing database connection...";
        QSqlDatabase::removeDatabase("stock_analysis");
    }

    qDebug() << "Creating database connection...";
    db_ = QSqlDatabase::addDatabase("QSQLITE", "stock_analysis");
    db_.setDatabaseName(dbPath_);

    qDebug() << "Opening database...";
    if (!db_.open()) {
        status_ = DatabaseStatus::Error;
        lastError_ = QString("Failed to open database at %1: %2").arg(dbPath_, db_.lastError().text());
        qWarning() << "ERROR:" << lastError_;
        return false;
    }

    status_ = DatabaseStatus::Connected;
    lastError_.clear();
    qDebug() << "Database opened successfully";

    // 初始化数据库
    qDebug() << "Initializing database schema...";
    if (!initializeDatabase()) {
        qWarning() << "ERROR: Database initialization failed:" << lastError_;
        disconnect();
        return false;
    }

    qDebug() << "=== Database Connection Complete ===";
    return true;
}

void DatabaseManager::disconnect() {
    if (status_ == DatabaseStatus::Connected) {
        qDebug() << "Disconnecting from database...";
        db_.close();
        status_ = DatabaseStatus::Disconnected;
        qDebug() << "Database disconnected";
    }
}

DatabaseStatus DatabaseManager::status() const {
    return status_;
}

QString DatabaseManager::lastError() const {
    return lastError_;
}

QString DatabaseManager::getEmbeddedSchema() const {
    return R"(
PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS stocks (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    code TEXT NOT NULL UNIQUE,
    name TEXT NOT NULL,
    market TEXT NOT NULL,
    type TEXT DEFAULT 'stock',
    sector TEXT,
    is_active BOOLEAN DEFAULT 1,
    added_time DATETIME DEFAULT CURRENT_TIMESTAMP,
    last_update DATETIME DEFAULT CURRENT_TIMESTAMP,
    CHECK (length(code) >= 6),
    CHECK (market IN ('SH', 'SZ')),
    CHECK (type IN ('stock', 'index', 'fund'))
);

CREATE INDEX IF NOT EXISTS idx_stocks_code ON stocks(code);
CREATE INDEX IF NOT EXISTS idx_stocks_market ON stocks(market);

CREATE TABLE IF NOT EXISTS kline_data (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    stock_id INTEGER NOT NULL,
    date_time DATETIME NOT NULL,
    open REAL NOT NULL,
    high REAL NOT NULL,
    low REAL NOT NULL,
    close REAL NOT NULL,
    volume REAL NOT NULL,
    amount REAL,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (stock_id) REFERENCES stocks(id) ON DELETE CASCADE,
    UNIQUE(stock_id, date_time)
);

CREATE INDEX IF NOT EXISTS idx_kline_stock_date ON kline_data(stock_id, date_time);
CREATE INDEX IF NOT EXISTS idx_kline_date ON kline_data(date_time);

CREATE TABLE IF NOT EXISTS analysis_results (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    stock_id INTEGER NOT NULL,
    algorithm TEXT NOT NULL DEFAULT 'square_root',
    analysis_date DATE NOT NULL,
    analysis_time DATETIME NOT NULL,
    parameters TEXT,
    results TEXT,
    description TEXT,
    confidence REAL DEFAULT 0.0,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (stock_id) REFERENCES stocks(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_analysis_stock ON analysis_results(stock_id);
CREATE INDEX IF NOT EXISTS idx_analysis_date ON analysis_results(analysis_date);
CREATE INDEX IF NOT EXISTS idx_analysis_algorithm ON analysis_results(algorithm);

CREATE TABLE IF NOT EXISTS sync_history (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    stock_id INTEGER NOT NULL,
    sync_type TEXT NOT NULL,
    start_date DATE,
    end_date DATE,
    records_count INTEGER DEFAULT 0,
    status TEXT DEFAULT 'success',
    error_message TEXT,
    sync_time DATETIME DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (stock_id) REFERENCES stocks(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_sync_stock ON sync_history(stock_id);
CREATE INDEX IF NOT EXISTS idx_sync_time ON sync_history(sync_time);

CREATE TABLE IF NOT EXISTS config (
    key TEXT PRIMARY KEY,
    value TEXT,
    description TEXT,
    updated_at DATETIME DEFAULT CURRENT_TIMESTAMP
);
)";
}

bool DatabaseManager::initializeDatabase() {
    qDebug() << "--- Database Initialization Start ---";
    
    if (status_ != DatabaseStatus::Connected) {
        qWarning() << "ERROR: Database not connected, cannot initialize";
        return false;
    }

    // 检查是否已经初始化
    // 先检查config表是否存在，如果不存在则说明未初始化
    qDebug() << "Checking if database is already initialized...";
    QSqlQuery checkTableQuery(db_);
    checkTableQuery.prepare("SELECT name FROM sqlite_master WHERE type='table' AND name='app_config'");
    bool configTableExists = false;
    if (checkTableQuery.exec() && checkTableQuery.next()) {
        configTableExists = true;
        qDebug() << "app_config table exists, checking initialization flag...";
        QVariant initialized = getConfig("schema_initialized");
        if (initialized.toString() == "true") {
            qDebug() << "Database already initialized, skipping schema creation";
            return true;
        }
    } else {
        qDebug() << "app_config table does not exist, database needs initialization";
    }
    qDebug() << "Database not initialized, proceeding with schema creation";

    QString schema;
    
    // 尝试从文件加载schema
    qDebug() << "Searching for schema.sql file...";
    QStringList possiblePaths = {
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../database/schema.sql"),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../../database/schema.sql"),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("database/schema.sql"),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../source/repos/stocks/database/schema.sql"),
        QDir::current().absoluteFilePath("database/schema.sql"),
        QDir::current().absoluteFilePath("../database/schema.sql")
    };
    
    bool schemaLoaded = false;
    for (const QString& schemaPath : possiblePaths) {
        qDebug() << "  Checking:" << schemaPath;
        if (QFile::exists(schemaPath)) {
            QFile schemaFile(schemaPath);
            if (schemaFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
                schema = QString::fromUtf8(schemaFile.readAll());
                schemaFile.close();
                schemaLoaded = true;
                qDebug() << "  ✓ Schema file loaded from:" << schemaPath;
                qDebug() << "  Schema size:" << schema.length() << "characters";
                break;
            } else {
                qDebug() << "  ✗ Cannot open file:" << schemaFile.errorString();
            }
        }
    }
    
    // 如果文件不存在，使用内嵌的SQL
    if (!schemaLoaded) {
        qWarning() << "Schema file not found in any of the checked paths, using embedded SQL";
        schema = getEmbeddedSchema();
        qDebug() << "Embedded schema size:" << schema.length() << "characters";
    }

    // 分割SQL语句并执行
    qDebug() << "Parsing SQL statements...";

    // 改进的SQL语句解析：正确处理多行语句和注释
    QStringList statements = parseSqlStatements(schema);
    qDebug() << "Found" << statements.size() << "potential SQL statements";

    // 过滤有效语句并按类型分类
    QStringList pragmaStatements;
    QStringList createTableStatements;
    QStringList createIndexStatements;
    QStringList createViewStatements;
    QStringList createTriggerStatements;
    QStringList insertStatements;
    QStringList otherStatements;

    qDebug() << "Classifying statements...";
    for (int i = 0; i < statements.size(); ++i) {
        const QString& stmt = statements[i];
        // 清理语句：移除首尾空白，但保留内部结构
        QString cleaned = stmt.trimmed();

        if (cleaned.isEmpty()) {
            continue;
        }

        // 获取语句类型（前几个单词）
        QString upper = cleaned.toUpper();
        QString firstWords = upper.left(50);  // 获取前50个字符用于判断

        qDebug() << QString("Statement %1: %2...").arg(i+1).arg(firstWords.left(60));

        if (firstWords.startsWith("PRAGMA")) {
            pragmaStatements.append(cleaned);
            qDebug() << "  -> Classified as PRAGMA";
        } else if (firstWords.contains("CREATE TABLE")) {
            createTableStatements.append(cleaned);
            qDebug() << "  -> Classified as CREATE TABLE";
        } else if (firstWords.contains("CREATE INDEX") || firstWords.contains("CREATE UNIQUE INDEX")) {
            createIndexStatements.append(cleaned);
            qDebug() << "  -> Classified as CREATE INDEX";
        } else if (firstWords.contains("CREATE VIEW")) {
            createViewStatements.append(cleaned);
            qDebug() << "  -> Classified as CREATE VIEW";
        } else if (firstWords.contains("CREATE TRIGGER")) {
            createTriggerStatements.append(cleaned);
            qDebug() << "  -> Classified as CREATE TRIGGER";
        } else if (firstWords.startsWith("INSERT")) {
            insertStatements.append(cleaned);
            qDebug() << "  -> Classified as INSERT";
        } else {
            otherStatements.append(cleaned);
            qDebug() << "  -> Classified as OTHER";
        }
    }
    
    qDebug() << "Categorized statements:";
    qDebug() << "  PRAGMA:" << pragmaStatements.size();
    qDebug() << "  CREATE TABLE:" << createTableStatements.size();
    qDebug() << "  CREATE INDEX:" << createIndexStatements.size();
    qDebug() << "  CREATE VIEW:" << createViewStatements.size();
    qDebug() << "  CREATE TRIGGER:" << createTriggerStatements.size();
    qDebug() << "  INSERT:" << insertStatements.size();
    qDebug() << "  Other:" << otherStatements.size();
    
    // 按正确顺序执行：PRAGMA -> CREATE TABLE -> CREATE INDEX -> CREATE VIEW -> CREATE TRIGGER -> INSERT -> Other
    QStringList orderedStatements;
    orderedStatements << pragmaStatements;
    orderedStatements << createTableStatements;
    orderedStatements << createIndexStatements;
    orderedStatements << createViewStatements;
    orderedStatements << createTriggerStatements;
    orderedStatements << insertStatements;
    orderedStatements << otherStatements;
    
    qDebug() << "Total statements to execute:" << orderedStatements.size();
    
    QSqlQuery query(db_);

    qDebug() << "Starting database transaction...";
    db_.transaction();
    bool success = true;
    int executedCount = 0;

    for (int i = 0; i < orderedStatements.size(); ++i) {
        const QString& statement = orderedStatements[i];
        QString preview = statement.left(80);
        qDebug() << QString("Executing statement %1/%2: %3...").arg(i + 1).arg(orderedStatements.size()).arg(preview);

        // 执行语句（QSqlQuery不需要分号）
        QString execStatement = statement.trimmed();
        
        // 调试：输出完整语句的前200个字符
        if (i < 3) {  // 只输出前3条语句的详细信息
            qDebug() << "Full statement preview:" << execStatement.left(200);
        }

        if (!query.exec(execStatement)) {
            QString errorMsg = query.lastError().text();
            lastError_ = QString("Failed to execute schema statement %1: %2\nError: %3")
                        .arg(i + 1)
                        .arg(preview)
                        .arg(errorMsg);
            qWarning() << "ERROR:" << lastError_;
            qWarning() << "Full statement:" << execStatement.left(200);
            success = false;
            break;
        }
        executedCount++;
    }

    if (success) {
        qDebug() << "All statements executed successfully (" << executedCount << "statements)";
        qDebug() << "Committing transaction...";
        db_.commit();
        qDebug() << "Setting schema_initialized flag...";
        setConfig("schema_initialized", "true");
        qDebug() << "✓ Database schema initialized successfully";
    } else {
        qWarning() << "Rolling back transaction due to errors...";
        db_.rollback();
    }

    qDebug() << "--- Database Initialization Complete ---";
    return success;
}

bool DatabaseManager::upgradeDatabase() {
    // TODO: 实现数据库升级逻辑
    return true;
}

// ========== 股票信息管理 ==========

DatabaseResult DatabaseManager::addStock(const StockInfo& stock) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    if (stock.code.isEmpty() || stock.name.isEmpty()) {
        return DatabaseResult(false, "Stock code and name cannot be empty");
    }

    QString query = "INSERT OR REPLACE INTO stocks "
                   "(code, name, market, type, sector, is_active) VALUES "
                   "(:code, :name, :market, :type, :sector, :is_active)";

    QVariantList params;
    params << stock.code << stock.name << stock.market
           << stock.type << (stock.sector.isEmpty() ? QVariant(QVariant::String) : stock.sector) << stock.isActive;

    DatabaseResult result = executeUpdateQuery(query, params, "addStock");
    if (result.success) {
        result.affectedRows = 1;
    }
    return result;
}

DatabaseResult DatabaseManager::updateStock(const StockInfo& stock) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    QString query = "UPDATE stocks SET "
                   "name = :name, market = :market, type = :type, "
                   "sector = :sector, is_active = :is_active "
                   "WHERE code = :code";

    QVariantList params;
    params << stock.name << stock.market << stock.type
           << stock.sector << stock.isActive << stock.code;

    return executeUpdateQuery(query, params, "updateStock");
}

DatabaseResult DatabaseManager::removeStock(const QString& stockCode) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    QString query = "DELETE FROM stocks WHERE code = :code";
    QVariantList params;
    params << stockCode;

    return executeUpdateQuery(query, params, "removeStock");
}

QVector<StockInfo> DatabaseManager::getAllStocks(bool activeOnly) {
    QVector<StockInfo> stocks;

    if (status_ != DatabaseStatus::Connected) {
        return stocks;
    }

    QString query = "SELECT code, name, market, type, sector, is_active FROM stocks";
    if (activeOnly) {
        query += " WHERE is_active = 1";
    }
    query += " ORDER BY code";

    QSqlQuery sqlQuery(db_);
    if (!executeQuery(sqlQuery, "getAllStocks")) {
        return stocks;
    }

    if (!sqlQuery.exec(query)) {
        lastError_ = sqlQuery.lastError().text();
        return stocks;
    }

    while (sqlQuery.next()) {
        StockInfo stock;
        stock.code = sqlQuery.value(0).toString();
        stock.name = sqlQuery.value(1).toString();
        stock.market = sqlQuery.value(2).toString();
        stock.type = sqlQuery.value(3).toString();
        stock.sector = sqlQuery.value(4).toString();
        stock.isActive = sqlQuery.value(5).toBool();

        stocks.append(stock);
    }

    return stocks;
}

StockInfo DatabaseManager::getStockByCode(const QString& code) {
    StockInfo stock;

    if (status_ != DatabaseStatus::Connected || code.isEmpty()) {
        return stock;
    }

    QString query = "SELECT name, market, type, sector, is_active FROM stocks WHERE code = :code";
    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":code", code);

    if (!executeQuery(sqlQuery, "getStockByCode")) {
        return stock;
    }

    if (sqlQuery.next()) {
        stock.code = code;
        stock.name = sqlQuery.value(0).toString();
        stock.market = sqlQuery.value(1).toString();
        stock.type = sqlQuery.value(2).toString();
        stock.sector = sqlQuery.value(3).toString();
        stock.isActive = sqlQuery.value(4).toBool();
    }

    return stock;
}

bool DatabaseManager::stockExists(const QString& code) {
    if (status_ != DatabaseStatus::Connected || code.isEmpty()) {
        return false;
    }

    QString query = "SELECT COUNT(*) FROM stocks WHERE code = :code";
    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":code", code);

    if (!executeQuery(sqlQuery, "stockExists")) {
        return false;
    }

    return sqlQuery.next() && sqlQuery.value(0).toInt() > 0;
}

// ========== K线数据管理 ==========

DatabaseResult DatabaseManager::saveKLineData(int stockId, const QVector<StockKLine>& klineData) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    if (stockId <= 0 || klineData.isEmpty()) {
        return DatabaseResult(false, "Invalid stock ID or empty kline data");
    }

    db_.transaction();
    bool success = true;
    int insertedCount = 0;

    QString query = "INSERT OR REPLACE INTO stock_kline_daily "
                   "(stock_id, trade_date, open_price, high_price, low_price, close_price, volume, amount) "
                   "VALUES (:stock_id, :trade_date, :open_price, :high_price, :low_price, :close_price, :volume, :amount)";

    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);

    for (const StockKLine& kline : klineData) {
        sqlQuery.bindValue(":stock_id", stockId);
        sqlQuery.bindValue(":trade_date", kline.dateTime.date().toString("yyyy-MM-dd"));
        sqlQuery.bindValue(":open_price", kline.open);
        sqlQuery.bindValue(":high_price", kline.high);
        sqlQuery.bindValue(":low_price", kline.low);
        sqlQuery.bindValue(":close_price", kline.close);
        sqlQuery.bindValue(":volume", kline.volume);
        sqlQuery.bindValue(":amount", kline.amount);

        if (!sqlQuery.exec()) {
            lastError_ = sqlQuery.lastError().text();
            success = false;
            break;
        }
        insertedCount++;
    }

    if (success) {
        db_.commit();
        return DatabaseResult(true, "", insertedCount);
    } else {
        db_.rollback();
        return DatabaseResult(false, lastError_, insertedCount);
    }
}

DatabaseResult DatabaseManager::saveKLineData(const QString& stockCode, const QVector<StockKLine>& klineData) {
    int stockId = getStockId(stockCode);
    if (stockId <= 0) {
        return DatabaseResult(false, "Stock not found: " + stockCode);
    }
    return saveKLineData(stockId, klineData);
}

QVector<StockKLine> DatabaseManager::getKLineData(const QString& stockCode,
                                              const QDateTime& startDate,
                                              const QDateTime& endDate,
                                              int limit) {
    QVector<StockKLine> klineData;

    if (status_ != DatabaseStatus::Connected || stockCode.isEmpty()) {
        return klineData;
    }

    int stockId = getStockId(stockCode);
    if (stockId <= 0) {
        return klineData;
    }

    QString query = "SELECT trade_date, open_price, high_price, low_price, close_price, volume, amount "
                   "FROM stock_kline_daily WHERE stock_id = :stock_id";

    if (startDate.isValid()) {
        query += " AND trade_date >= :start_date";
    }
    if (endDate.isValid()) {
        query += " AND trade_date <= :end_date";
    }

    query += " ORDER BY trade_date DESC";

    if (limit > 0) {
        query += " LIMIT :limit";
    }

    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":stock_id", stockId);

    if (startDate.isValid()) {
        sqlQuery.bindValue(":start_date", startDate.date().toString("yyyy-MM-dd"));
    }
    if (endDate.isValid()) {
        sqlQuery.bindValue(":end_date", endDate.date().toString("yyyy-MM-dd"));
    }
    if (limit > 0) {
        sqlQuery.bindValue(":limit", limit);
    }

    if (!executeQuery(sqlQuery, "getKLineData")) {
        return klineData;
    }

    while (sqlQuery.next()) {
        QDate date = QDate::fromString(sqlQuery.value(0).toString(), "yyyy-MM-dd");
        double open = sqlQuery.value(1).toDouble();
        double high = sqlQuery.value(2).toDouble();
        double low = sqlQuery.value(3).toDouble();
        double close = sqlQuery.value(4).toDouble();
        qint64 volume = sqlQuery.value(5).toLongLong();
        double amount = sqlQuery.value(6).toDouble();

        StockKLine kline(QDateTime(date, QTime(15, 0, 0)), open, high, low, close, volume, amount);
        klineData.append(kline);
    }

    return klineData;
}

DatabaseResult DatabaseManager::clearKLineData(const QString& stockCode) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    int stockId = getStockId(stockCode);
    if (stockId <= 0) {
        return DatabaseResult(false, "Stock not found: " + stockCode);
    }

    QString query = "DELETE FROM stock_kline_daily WHERE stock_id = :stock_id";
    QVariantList params;
    params << stockId;

    return executeUpdateQuery(query, params, "clearKLineData");
}

QDateTime DatabaseManager::getLastKLineDate(const QString& stockCode) {
    if (status_ != DatabaseStatus::Connected || stockCode.isEmpty()) {
        return QDateTime();
    }

    int stockId = getStockId(stockCode);
    if (stockId <= 0) {
        return QDateTime();
    }

    QString query = "SELECT MAX(trade_date) FROM stock_kline_daily WHERE stock_id = :stock_id";
    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":stock_id", stockId);

    if (!executeQuery(sqlQuery, "getLastKLineDate")) {
        return QDateTime();
    }

    if (sqlQuery.next()) {
        QString dateStr = sqlQuery.value(0).toString();
        if (!dateStr.isEmpty()) {
            QDate date = QDate::fromString(dateStr, "yyyy-MM-dd");
            return QDateTime(date, QTime(15, 0, 0));
        }
    }

    return QDateTime();
}

// ========== 分析结果管理 ==========

DatabaseResult DatabaseManager::saveAnalysisResult(const AnalysisResult& result) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    if (result.stockCode.isEmpty() || result.algorithm.isEmpty()) {
        return DatabaseResult(false, "Stock code and algorithm cannot be empty");
    }

    int stockId = getStockId(result.stockCode);
    if (stockId <= 0) {
        return DatabaseResult(false, "Stock not found: " + result.stockCode);
    }

    QString query = "INSERT INTO analysis_results "
                   "(stock_id, algorithm, analysis_date, parameters, results, description, confidence) "
                   "VALUES (:stock_id, :algorithm, :analysis_date, :parameters, :results, :description, :confidence)";

    QVariantList params;
    params << stockId << result.algorithm << result.analysisDate.toString("yyyy-MM-dd")
           << QJsonDocument(result.parameters).toJson(QJsonDocument::Compact)
           << QJsonDocument(result.results).toJson(QJsonDocument::Compact)
           << result.description << result.confidence;

    return executeUpdateQuery(query, params, "saveAnalysisResult");
}

QVector<AnalysisResult> DatabaseManager::getAnalysisResults(const QString& stockCode,
                                                          const QString& algorithm,
                                                          int limit) {
    QVector<AnalysisResult> results;

    if (status_ != DatabaseStatus::Connected || stockCode.isEmpty()) {
        return results;
    }

    int stockId = getStockId(stockCode);
    if (stockId <= 0) {
        return results;
    }

    QString query = "SELECT algorithm, analysis_date, parameters, results, description, confidence, created_time "
                   "FROM analysis_results WHERE stock_id = :stock_id";

    if (!algorithm.isEmpty()) {
        query += " AND algorithm = :algorithm";
    }

    query += " ORDER BY analysis_date DESC, created_time DESC";

    if (limit > 0) {
        query += " LIMIT :limit";
    }

    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":stock_id", stockId);

    if (!algorithm.isEmpty()) {
        sqlQuery.bindValue(":algorithm", algorithm);
    }
    if (limit > 0) {
        sqlQuery.bindValue(":limit", limit);
    }

    if (!executeQuery(sqlQuery, "getAnalysisResults")) {
        return results;
    }

    while (sqlQuery.next()) {
        AnalysisResult result;
        result.stockCode = stockCode;
        result.algorithm = sqlQuery.value(0).toString();
        result.analysisDate = QDate::fromString(sqlQuery.value(1).toString(), "yyyy-MM-dd");
        result.parameters = QJsonDocument::fromJson(sqlQuery.value(2).toString().toUtf8()).object();
        result.results = QJsonDocument::fromJson(sqlQuery.value(3).toString().toUtf8()).object();
        result.description = sqlQuery.value(4).toString();
        result.confidence = sqlQuery.value(5).toDouble();
        result.analysisTime = QDateTime::fromString(sqlQuery.value(6).toString(), Qt::ISODate);

        results.append(result);
    }

    return results;
}

DatabaseResult DatabaseManager::removeAnalysisResults(const QString& stockCode,
                                                    const QString& algorithm) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    int stockId = getStockId(stockCode);
    if (stockId <= 0) {
        return DatabaseResult(false, "Stock not found: " + stockCode);
    }

    QString query = "DELETE FROM analysis_results WHERE stock_id = :stock_id";
    QVariantList params;
    params << stockId;

    if (!algorithm.isEmpty()) {
        query += " AND algorithm = :algorithm";
        params << algorithm;
    }

    return executeUpdateQuery(query, params, "removeAnalysisResults");
}

// ========== 配置管理 ==========

QVariant DatabaseManager::getConfig(const QString& key, const QVariant& defaultValue) {
    if (status_ != DatabaseStatus::Connected || key.isEmpty()) {
        return defaultValue;
    }

    // 检查app_config表是否存在
    QSqlQuery checkTableQuery(db_);
    checkTableQuery.prepare("SELECT name FROM sqlite_master WHERE type='table' AND name='app_config'");
    if (!checkTableQuery.exec() || !checkTableQuery.next()) {
        // 表不存在，返回默认值
        return defaultValue;
    }

    QString query = "SELECT value FROM app_config WHERE key = :key";
    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":key", key);

    if (!executeQuery(sqlQuery, "getConfig")) {
        return defaultValue;
    }

    if (sqlQuery.next()) {
        QString valueStr = sqlQuery.value(0).toString();
        // 尝试转换为适当的类型
        if (valueStr == "true" || valueStr == "false") {
            return valueStr == "true";
        }
        bool ok;
        int intValue = valueStr.toInt(&ok);
        if (ok) return intValue;
        double doubleValue = valueStr.toDouble(&ok);
        if (ok) return doubleValue;
        return valueStr;
    }

    return defaultValue;
}

DatabaseResult DatabaseManager::setConfig(const QString& key, const QVariant& value,
                                        const QString& description) {
    if (status_ != DatabaseStatus::Connected || key.isEmpty()) {
        return DatabaseResult(false, "Database not connected or invalid key");
    }

    QString query = "INSERT OR REPLACE INTO app_config (key, value, description) "
                   "VALUES (:key, :value, :description)";

    QVariantList params;
    params << key << value.toString() << description;

    return executeUpdateQuery(query, params, "setConfig");
}

// ========== 同步历史管理 ==========

DatabaseResult DatabaseManager::recordSyncHistory(int stockId, const QString& syncType,
                                                const QDate& startDate, const QDate& endDate,
                                                int recordsCount, const QString& status,
                                                const QString& errorMessage, int durationMs) {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    QString query = "INSERT INTO sync_history "
                   "(stock_id, sync_type, start_date, end_date, records_count, status, error_message, duration_ms) "
                   "VALUES (:stock_id, :sync_type, :start_date, :end_date, :records_count, :status, :error_message, :duration_ms)";

    QVariantList params;
    params << (stockId > 0 ? QVariant(stockId) : QVariant(QMetaType::fromType<int>()))
           << syncType
           << (startDate.isValid() ? QVariant(startDate.toString("yyyy-MM-dd")) : QVariant(QMetaType::fromType<QString>()))
           << (endDate.isValid() ? QVariant(endDate.toString("yyyy-MM-dd")) : QVariant(QMetaType::fromType<QString>()))
           << recordsCount << status << errorMessage << durationMs;

    return executeUpdateQuery(query, params, "recordSyncHistory");
}

QVector<QVariantMap> DatabaseManager::getSyncHistory(int limit) {
    QVector<QVariantMap> history;

    if (status_ != DatabaseStatus::Connected) {
        return history;
    }

    QString query = "SELECT stock_id, sync_type, start_date, end_date, records_count, "
                   "status, error_message, sync_time, duration_ms FROM sync_history "
                   "ORDER BY sync_time DESC";

    if (limit > 0) {
        query += " LIMIT :limit";
    }

    QSqlQuery sqlQuery(db_);
    if (limit > 0) {
        sqlQuery.prepare(query);
        sqlQuery.bindValue(":limit", limit);
    } else {
        sqlQuery.prepare(query);
    }

    if (!executeQuery(sqlQuery, "getSyncHistory")) {
        return history;
    }

    while (sqlQuery.next()) {
        QVariantMap record;
        record["stock_id"] = sqlQuery.value(0);
        record["sync_type"] = sqlQuery.value(1);
        record["start_date"] = sqlQuery.value(2);
        record["end_date"] = sqlQuery.value(3);
        record["records_count"] = sqlQuery.value(4);
        record["status"] = sqlQuery.value(5);
        record["error_message"] = sqlQuery.value(6);
        record["sync_time"] = sqlQuery.value(7);
        record["duration_ms"] = sqlQuery.value(8);
        history.append(record);
    }

    return history;
}

// ========== 统计信息 ==========

int DatabaseManager::getStockCount() {
    if (status_ != DatabaseStatus::Connected) {
        return 0;
    }

    QString query = "SELECT COUNT(*) FROM stocks WHERE is_active = 1";
    QSqlQuery sqlQuery(db_);

    if (!executeQuery(sqlQuery, "getStockCount")) {
        return 0;
    }

    return sqlQuery.next() ? sqlQuery.value(0).toInt() : 0;
}

int DatabaseManager::getTotalKLineRecords() {
    if (status_ != DatabaseStatus::Connected) {
        return 0;
    }

    QString query = "SELECT COUNT(*) FROM stock_kline_daily";
    QSqlQuery sqlQuery(db_);

    if (!executeQuery(sqlQuery, "getTotalKLineRecords")) {
        return 0;
    }

    return sqlQuery.next() ? sqlQuery.value(0).toInt() : 0;
}

QDateTime DatabaseManager::getLastUpdateTime() {
    if (status_ != DatabaseStatus::Connected) {
        return QDateTime();
    }

    QString query = "SELECT MAX(updated_time) FROM stocks";
    QSqlQuery sqlQuery(db_);

    if (!executeQuery(sqlQuery, "getLastUpdateTime")) {
        return QDateTime();
    }

    if (sqlQuery.next()) {
        QString dateStr = sqlQuery.value(0).toString();
        if (!dateStr.isEmpty()) {
            return QDateTime::fromString(dateStr, Qt::ISODate);
        }
    }

    return QDateTime();
}

// ========== 数据库维护 ==========

DatabaseResult DatabaseManager::vacuum() {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    QSqlQuery sqlQuery(db_);
    if (!sqlQuery.exec("VACUUM")) {
        return DatabaseResult(false, sqlQuery.lastError().text());
    }

    return DatabaseResult(true, "", 0);
}

DatabaseResult DatabaseManager::optimize() {
    if (status_ != DatabaseStatus::Connected) {
        return DatabaseResult(false, "Database not connected");
    }

    // SQLite优化命令
    QStringList optimizeQueries = {
        "PRAGMA optimize",
        "ANALYZE"
    };

    for (const QString& query : optimizeQueries) {
        QSqlQuery sqlQuery(db_);
        if (!sqlQuery.exec(query)) {
            return DatabaseResult(false, sqlQuery.lastError().text());
        }
    }

    return DatabaseResult(true, "", 0);
}

// ========== 辅助方法 ==========

int DatabaseManager::getStockId(const QString& stockCode) {
    if (status_ != DatabaseStatus::Connected || stockCode.isEmpty()) {
        return -1;
    }

    QString query = "SELECT id FROM stocks WHERE code = :code AND is_active = 1";
    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);
    sqlQuery.bindValue(":code", stockCode);

    if (!executeQuery(sqlQuery, "getStockId")) {
        return -1;
    }

    return sqlQuery.next() ? sqlQuery.value(0).toInt() : -1;
}

bool DatabaseManager::executeQuery(QSqlQuery& query, const QString& errorContext) {
    if (!query.exec()) {
        lastError_ = QString("%1: %2").arg(errorContext, query.lastError().text());
        qWarning() << lastError_;
        return false;
    }
    return true;
}

DatabaseResult DatabaseManager::executeUpdateQuery(const QString& query,
                                                 const QVariantList& params,
                                                 const QString& errorContext) {
    QSqlQuery sqlQuery(db_);
    sqlQuery.prepare(query);

    for (int i = 0; i < params.size(); ++i) {
        sqlQuery.bindValue(i, params[i]);
    }

    if (!executeQuery(sqlQuery, errorContext)) {
        return DatabaseResult(false, lastError_, 0);
    }

    return DatabaseResult(true, "", sqlQuery.numRowsAffected());
}

// ========== SQL语句解析辅助方法 ==========

QStringList DatabaseManager::parseSqlStatements(const QString& sqlText) {
    QStringList statements;
    QString currentStatement;
    bool inString = false;
    bool inComment = false;
    QChar stringChar;
    int braceDepth = 0;  // 跟踪括号深度，用于处理复杂的CREATE语句
    int beginEndDepth = 0; // 跟踪BEGIN...END深度，用于处理触发器和函数

    qDebug() << "Starting SQL parsing, text length:" << sqlText.length();

    for (int i = 0; i < sqlText.length(); ++i) {
        QChar ch = sqlText[i];

        // 处理字符串
        if (!inComment && (ch == '\'' || ch == '"')) {
            if (!inString) {
                inString = true;
                stringChar = ch;
            } else if (ch == stringChar) {
                inString = false;
                stringChar = QChar();
            }
            currentStatement += ch;
            continue;
        }

        // 处理注释开始
        if (!inString && ch == '-' && i + 1 < sqlText.length() && sqlText[i + 1] == '-') {
            inComment = true;
            currentStatement += ch;
            continue;
        }

        // 处理注释结束（换行符）
        if (inComment && ch == '\n') {
            inComment = false;
            currentStatement += ch;
            continue;
        }

        // 如果在注释中，跳过内容处理
        if (inComment) {
            currentStatement += ch;
            continue;
        }

        // 简单的BEGIN/END跟踪 - 检查当前字符序列
        if (!inString && !inComment && beginEndDepth == 0) {
            // 检查是否是BEGIN
            if (i + 4 < sqlText.length() &&
                sqlText.mid(i, 5).toUpper() == "BEGIN") {
                beginEndDepth++;
            }
        } else if (!inString && !inComment && beginEndDepth > 0) {
            // 检查是否是END
            if (i + 2 < sqlText.length() &&
                sqlText.mid(i, 3).toUpper() == "END") {
                beginEndDepth--;
            }
        }

        // 跟踪括号深度
        if (!inString && !inComment) {
            if (ch == '(') {
                braceDepth++;
            } else if (ch == ')') {
                braceDepth--;
            }
        }

        // 处理分号 - 只有不在字符串、注释中且括号匹配且BEGIN/END匹配时才分割
        if (!inString && !inComment && ch == ';' && braceDepth == 0 && beginEndDepth == 0) {
            // 找到完整的语句
            currentStatement += ch;
            QString trimmed = currentStatement.trimmed();
            if (!trimmed.isEmpty() && trimmed != ";") {
                // 移除语句开头的注释行，但保留重要的SQL语句
                QString cleanedStatement = removeLeadingComments(trimmed);
                if (!cleanedStatement.isEmpty()) {
                    statements.append(cleanedStatement);
                    qDebug() << "Parsed statement:" << cleanedStatement.left(100) << "...";
                }
            }
            currentStatement.clear();
            braceDepth = 0;  // 重置括号深度
            beginEndDepth = 0; // 重置BEGIN/END深度
            continue;
        }

        currentStatement += ch;
    }

    // 处理最后一个语句（如果没有以分号结束）
    QString trimmed = currentStatement.trimmed();
    if (!trimmed.isEmpty() && trimmed != ";") {
        QString cleanedStatement = removeLeadingComments(trimmed);
        if (!cleanedStatement.isEmpty()) {
            statements.append(cleanedStatement);
            qDebug() << "Parsed final statement:" << cleanedStatement.left(100) << "...";
        }
    }

    qDebug() << "Total parsed statements:" << statements.size();
    return statements;
}

// 移除语句开头的注释行，但保留包含SQL关键字的行
QString DatabaseManager::removeLeadingComments(const QString& statement) {
    QStringList lines = statement.split('\n');
    QStringList cleanedLines;

    for (const QString& line : lines) {
        QString trimmed = line.trimmed();
        // 如果是独立的注释行（以--开头且不包含SQL关键字），跳过
        if (trimmed.startsWith("--") &&
            !trimmed.contains("CHECK") &&
            !trimmed.contains("FOREIGN") &&
            !trimmed.contains("PRIMARY") &&
            !trimmed.contains("UNIQUE") &&
            !trimmed.contains("REFERENCES")) {
            continue;
        }
        // 保留所有非注释行
        cleanedLines.append(line);
    }

    return cleanedLines.join('\n').trimmed();
}
