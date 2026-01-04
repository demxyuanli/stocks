#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>
#include <cmath>
#include "StockData.h"

// Gravity model analysis result point
struct GravityAnalysisPoint {
    QDateTime dateTime;
    double price;
    double predictedPrice;
    double predictedVolume;
    double confidence;
    QString description;
    
    GravityAnalysisPoint() : price(0.0), predictedPrice(0.0), predictedVolume(0.0), confidence(0.0) {}
};

// Gravity model analysis result
struct GravityModelAnalysisResult {
    QString stockCode;
    QDateTime analysisTime;
    QVector<GravityAnalysisPoint> predictionPoints;
    double trendDirection;  // 1.0: up, -1.0: down, 0.0: sideways
    double confidence;      // Overall confidence 0.0-1.0
    QString summary;
    
    // Gravity model parameters
    double gravityConstant;      // G in the formula
    double priceMass;            // Price "mass" (M_i)
    double volumeMass;           // Volume "mass" (M_j)
    double timeDistance;        // Time distance factor
    
    GravityModelAnalysisResult() 
        : trendDirection(0.0), confidence(0.0)
        , gravityConstant(1.0), priceMass(0.0), volumeMass(0.0), timeDistance(1.0) {}
    
    QJsonObject toJson() const;
    static GravityModelAnalysisResult fromJson(const QJsonObject& obj);
};

/**
 * @brief Gravity Model Analysis Algorithm
 * 
 * This class implements a gravity model for stock price prediction.
 * The algorithm models price and volume as "masses" that attract each other over time.
 * 
 * Key Formulas:
 * - Price mass: M_price = (open + high + low + close) / 4 * priceMassFactor
 * - Volume mass: M_volume = (volume / avg_volume) * volumeMassFactor
 * - Time distance: D = exp(alpha * days), where alpha = 0.1 * timeDistanceFactor
 * - Gravity force: F = G * (M_i * M_j) / D
 * - Predicted price: weighted average of historical prices by gravity force
 * 
 * Parameters:
 * - gravityConstant_: G in the formula F = G * (M_i * M_j) / D (default: 1.0)
 * - priceMassFactor_: Weight for price "mass" (default: 1.0)
 * - volumeMassFactor_: Weight for volume "mass" (default: 0.5)
 * - timeDistanceFactor_: Controls time decay rate (default: 1.0)
 * - confidenceThreshold_: Minimum confidence for predictions (default: 0.5)
 * 
 * Limitations:
 * - Gravity model is a heuristic, not based on physical laws
 * - Time distance uses exponential decay, may not capture all market dynamics
 * - Mass definitions are simplified approximations
 */
class GravityModelAnalysis : public QObject {
    Q_OBJECT

public:
    explicit GravityModelAnalysis(QObject *parent = nullptr);
    ~GravityModelAnalysis();

    /**
     * @brief Execute gravity model analysis
     * @param stockData Stock data containing K-line history
     * @param predictionDays Number of days to predict (1-365, default: 30)
     * @return Analysis result with predictions
     */
    GravityModelAnalysisResult analyze(const StockData& stockData, int predictionDays = 30);
    
    /**
     * @brief Set gravity constant G
     * @param constant Gravity constant (must be >= 0.1)
     */
    void setGravityConstant(double constant);
    
    /**
     * @brief Set price mass factor
     * @param factor Price mass factor (must be >= 0.1)
     */
    void setPriceMassFactor(double factor);
    
    /**
     * @brief Set volume mass factor
     * @param factor Volume mass factor (must be >= 0.1)
     */
    void setVolumeMassFactor(double factor);
    
    /**
     * @brief Set time distance factor
     * @param factor Time distance factor (must be >= 0.1)
     */
    void setTimeDistanceFactor(double factor);
    
    /**
     * @brief Set confidence threshold
     * @param threshold Confidence threshold (0.0-1.0)
     */
    void setConfidenceThreshold(double threshold);
    
    /**
     * @brief Get gravity constant
     * @return Gravity constant value
     */
    double getGravityConstant() const;
    
    /**
     * @brief Get price mass factor
     * @return Price mass factor value
     */
    double getPriceMassFactor() const;
    
    /**
     * @brief Get volume mass factor
     * @return Volume mass factor value
     */
    double getVolumeMassFactor() const;
    
    /**
     * @brief Get time distance factor
     * @return Time distance factor value
     */
    double getTimeDistanceFactor() const;
    
    /**
     * @brief Get confidence threshold
     * @return Confidence threshold value
     */
    double getConfidenceThreshold() const;

signals:
    void analysisCompleted(const GravityModelAnalysisResult& result);
    void analysisProgress(int current, int total);

private:
    // Gravity model parameters
    double gravityConstant_;      // G in F_ij = G * (M_i * M_j) / D_ij
    double priceMassFactor_;       // Factor for price "mass"
    double volumeMassFactor_;      // Factor for volume "mass"
    double timeDistanceFactor_;    // Factor for time distance
    double confidenceThreshold_;  // Minimum confidence threshold
    
    // Helper methods
    double calculatePriceMass(const QVector<StockKLine>& klineData, int index) const;
    double calculateVolumeMass(const QVector<StockKLine>& klineData, int index) const;
    double calculateTimeDistance(int days) const;
    double calculatePriceGravity(const QVector<StockKLine>& klineData, int currentIndex, int futureDays) const;
    double calculateVolumeGravity(const QVector<StockKLine>& klineData, int currentIndex, int futureDays) const;
    double calculateTrend(const QVector<StockKLine>& klineData) const;
    double calculateVolatility(const QVector<StockKLine>& klineData) const;
    QVector<GravityAnalysisPoint> generatePredictions(const QVector<StockKLine>& klineData, int days) const;
    QString generateSummary(const GravityModelAnalysisResult& result) const;
};

