#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>
#include <cmath>
#include "StockData.h"

// 分析结果点
struct AnalysisPoint {
    QDateTime dateTime;
    double price;
    double predictedPrice;
    double confidence;  // 置信度 0.0-1.0
    QString description;
    
    AnalysisPoint() : price(0.0), predictedPrice(0.0), confidence(0.0) {}
};

// 支撑/阻力位
struct SupportResistanceLevel {
    double price;
    QString type;  // "support" or "resistance"
    double strength;  // 强度 0.0-1.0
    QString description;
    
    SupportResistanceLevel() : price(0.0), strength(0.0) {}
};

// 平方根分析结果
struct SquareRootAnalysisResult {
    QString stockCode;
    QDateTime analysisTime;
    QVector<AnalysisPoint> predictionPoints;
    QVector<SupportResistanceLevel> supportLevels;
    QVector<SupportResistanceLevel> resistanceLevels;
    double trendDirection;  // 1.0: 上涨, -1.0: 下跌, 0.0: 横盘
    double confidence;     // 整体置信度
    QString summary;        // 分析摘要
    
    SquareRootAnalysisResult() : trendDirection(0.0), confidence(0.0) {}
    
    QJsonObject toJson() const;
    static SquareRootAnalysisResult fromJson(const QJsonObject& obj);
};

class SquareRootAnalysis : public QObject {
    Q_OBJECT

public:
    explicit SquareRootAnalysis(QObject *parent = nullptr);
    ~SquareRootAnalysis();

    // 执行平方根分析
    SquareRootAnalysisResult analyze(const StockData& stockData, int predictionDays = 30);
    
    // 设置分析参数
    void setBasePrice(double price);
    void setSquareRootStep(double step);
    void setConfidenceThreshold(double threshold);
    
    // 获取参数
    double getBasePrice() const;
    double getSquareRootStep() const;
    double getConfidenceThreshold() const;

signals:
    void analysisCompleted(const SquareRootAnalysisResult& result);
    void analysisProgress(int current, int total);

private:
    // 分析参数
    double basePrice_;
    double squareRootStep_;
    double confidenceThreshold_;
    
    // 辅助方法
    double calculateSquareRootLevel(double price) const;
    double calculatePriceFromSquareRoot(double sqrtLevel) const;
    QVector<double> generateSquareRootLevels(double minPrice, double maxPrice) const;
    double calculateTrend(const QVector<StockKLine>& klineData) const;
    double calculateSupportStrength(double price, const QVector<StockKLine>& klineData) const;
    double calculateResistanceStrength(double price, const QVector<StockKLine>& klineData) const;
    QVector<SupportResistanceLevel> findSupportLevels(const QVector<double>& levels, 
                                                      const QVector<StockKLine>& klineData) const;
    QVector<SupportResistanceLevel> findResistanceLevels(const QVector<double>& levels,
                                                         const QVector<StockKLine>& klineData) const;
    QVector<AnalysisPoint> generatePredictions(const QVector<StockKLine>& klineData,
                                              const QVector<SupportResistanceLevel>& supports,
                                              const QVector<SupportResistanceLevel>& resistances,
                                              int days) const;
    QString generateSummary(const SquareRootAnalysisResult& result) const;
};

