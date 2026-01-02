#pragma once

#include <QString>
#include <QDateTime>
#include <QVector>
#include <QJsonObject>
#include <QJsonArray>
#include <nlohmann/json.hpp>

// 股票K线数据结构
struct StockKLine {
    QDateTime dateTime;    // 时间
    double open;          // 开盘价
    double high;          // 最高价
    double low;           // 最低价
    double close;         // 收盘价
    double volume;        // 成交量
    double amount;        // 成交额（可选）

    StockKLine() : open(0), high(0), low(0), close(0), volume(0), amount(0) {}

    StockKLine(const QDateTime& dt, double o, double h, double l, double c, double v, double a = 0)
        : dateTime(dt), open(o), high(h), low(l), close(c), volume(v), amount(a) {}

    // 从JSON对象创建
    static StockKLine fromJson(const QJsonObject& obj);
    QJsonObject toJson() const;

    // 计算涨跌幅
    double changePercent() const { return open > 0 ? (close - open) / open * 100.0 : 0.0; }
};

// 股票基本信息
struct StockInfo {
    QString code;         // 股票代码（如：000001, 600000）
    QString name;         // 股票名称
    QString market;       // 市场（SH: 上海, SZ: 深圳）
    QString type;         // 类型（股票、指数等）
    QString sector;       // 板块/行业
    bool isActive;        // 是否活跃

    StockInfo() : isActive(true) {}

    StockInfo(const QString& c, const QString& n, const QString& m = "", const QString& t = "stock", const QString& s = "")
        : code(c), name(n), market(m), type(t), sector(s), isActive(true) {}

    // 从JSON对象创建
    static StockInfo fromJson(const QJsonObject& obj);
    QJsonObject toJson() const;

    // 获取完整代码（如：sh600000, sz000001）
    QString fullCode() const;
};

// 分析结果数据结构
struct AnalysisResult {
    QString stockCode;
    QDateTime analysisTime;
    QString algorithm;    // 算法名称（如：square_root）
    QDate analysisDate;   // 分析日期
    QJsonObject parameters; // 算法参数
    QJsonObject results;    // 分析结果
    QString description;   // 结果描述
    double confidence;     // 置信度 (0.0-1.0)

    AnalysisResult() : algorithm("square_root"), confidence(0.0) {}

    AnalysisResult(const QString& code, const QString& algo = "square_root")
        : stockCode(code), analysisTime(QDateTime::currentDateTime()),
          analysisDate(QDate::currentDate()), algorithm(algo), confidence(0.0) {}

    // 从JSON对象创建
    static AnalysisResult fromJson(const QJsonObject& obj);
    QJsonObject toJson() const;
};

// 股票数据管理类
class StockData {
public:
    StockData();
    ~StockData();

    // 股票信息管理
    void setStockInfo(const StockInfo& info);
    StockInfo getStockInfo() const;
    bool hasStockInfo() const;

    // K线数据管理
    void setKLineData(const QVector<StockKLine>& data);
    void addKLineData(const StockKLine& kline);
    void clearKLineData();
    const QVector<StockKLine>& getKLineData() const;
    int getKLineCount() const;

    // 获取指定时间范围的K线数据
    QVector<StockKLine> getKLineDataInRange(const QDateTime& start, const QDateTime& end) const;

    // 最新价格信息
    double getLatestPrice() const;
    double getChangePercent() const;
    QDateTime getLatestTime() const;

    // 数据验证
    bool isValid() const;
    QString validateData() const;

    // 序列化/反序列化
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject& obj);

    // 统计信息
    double getMaxPrice() const;
    double getMinPrice() const;
    double getAvgVolume() const;
    QDateTime getDataStartTime() const;
    QDateTime getDataEndTime() const;

private:
    StockInfo stockInfo_;
    QVector<StockKLine> klineData_;
    bool isValid_;
};
