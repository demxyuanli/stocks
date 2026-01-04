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

/**
 * @brief Square Root Analysis Algorithm
 * 
 * This class implements a square root level analysis for stock price prediction.
 * The algorithm:
 * 1. Generates square root price levels (sqrt-based support/resistance levels)
 * 2. Identifies support and resistance levels based on price touches
 * 3. Calculates trend direction and strength
 * 4. Generates price predictions considering trend, support/resistance, and volatility
 * 
 * Key Formulas:
 * - Square root level: level = sqrt(price_base) + step * n, price = level²
 * - Trend: average daily return rate over recent N days
 * - Support/Resistance strength: based on touch count and volume
 * - Prediction: P(t) = P(0) * (1 + trend * t) adjusted by support/resistance attraction
 * 
 * Parameters:
 * - basePrice_: Base price for square root level calculation (default: latest close price)
 * - squareRootStep_: Step size for square root levels (default: 1.0)
 * - confidenceThreshold_: Minimum strength for support/resistance levels (default: 0.5)
 * 
 * Limitations:
 * - Simplified trend model (linear extrapolation)
 * - Support/resistance attraction model is heuristic
 * - Volatility adjustment uses simplified sqrt(t) scaling
 */
class SquareRootAnalysis : public QObject {
    Q_OBJECT

public:
    explicit SquareRootAnalysis(QObject *parent = nullptr);
    ~SquareRootAnalysis();

    /**
     * @brief Execute square root analysis
     * @param stockData Stock data containing K-line history
     * @param predictionDays Number of days to predict (1-365, default: 30)
     * @return Analysis result with predictions and support/resistance levels
     */
    SquareRootAnalysisResult analyze(const StockData& stockData, int predictionDays = 30);
    
    /**
     * @brief Set base price for square root level calculation
     * @param price Base price (must be > 0)
     */
    void setBasePrice(double price);
    
    /**
     * @brief Set square root step size
     * @param step Step size (must be >= 0.1)
     */
    void setSquareRootStep(double step);
    
    /**
     * @brief Set confidence threshold for support/resistance levels
     * @param threshold Confidence threshold (0.0-1.0)
     */
    void setConfidenceThreshold(double threshold);
    
    /**
     * @brief Get base price
     * @return Base price value
     */
    double getBasePrice() const;
    
    /**
     * @brief Get square root step size
     * @return Step size value
     */
    double getSquareRootStep() const;
    
    /**
     * @brief Get confidence threshold
     * @return Confidence threshold value
     */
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


