#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>
#include <cmath>
#include <random>
#include "StockData.h"

// Market order structure
struct MarketOrder {
    double timestamp;  // Physical time (seconds since epoch or relative)
    int sign;          // +1 for buy, -1 for sell
    double volume;     // Order volume
    double price;      // Mid-price at the time
};

// Metaorder structure
struct MetaOrder {
    double Q;          // Total volume (absolute)
    int epsilon;       // Sign (+1 or -1)
    double delta_p;    // Price change from start to end
    double start_time;
    double end_time;
    QDateTime startDateTime;
    QDateTime endDateTime;
};

// Bin average for power law fitting
struct BinAverage {
    double avgQ;       // Average Q in bin
    double avgI;       // Average impact I = epsilon * delta_p
    int count;         // Number of samples in bin
};

// Power law fit result
struct PowerLawFit {
    double c;          // Coefficient
    double delta;      // Exponent
    double r_squared;  // R-squared value
    double error_bar;  // Error bar for delta
};

// Price impact analysis result
struct PriceImpactAnalysisResult {
    QString stockCode;
    QDateTime analysisTime;
    
    // Metaorder statistics
    int totalMetaOrders;
    QVector<MetaOrder> metaOrders;
    
    // Power law fit results
    PowerLawFit impactFit;  // I(Q) = c * Q^delta
    
    // Statistical measures
    double dailyVolume;     // V_D
    double dailyVolatility; // sigma_D
    double avgImpact;       // Average impact
    double maxImpact;       // Maximum impact
    
    // Analysis summary
    double confidence;      // Overall confidence 0.0-1.0
    QString summary;
    
    PriceImpactAnalysisResult() 
        : totalMetaOrders(0), dailyVolume(0.0), dailyVolatility(0.0)
        , avgImpact(0.0), maxImpact(0.0), confidence(0.0) {}
    
    QJsonObject toJson() const;
    static PriceImpactAnalysisResult fromJson(const QJsonObject& obj);
};

/**
 * @brief Price Impact Analysis Algorithm
 * 
 * This class implements price impact analysis based on the square root market impact law.
 * The algorithm:
 * 1. Converts K-line data to simulated market orders
 * 2. Identifies metaorders (aggregated orders of same direction)
 * 3. Calculates price impact for each metaorder
 * 4. Normalizes impacts by daily volume and volatility
 * 5. Fits power law: I(Q) = c * Q^delta using logarithmic linear regression
 * 
 * Key Formulas:
 * - Normalized volume: Q_norm = Q / V_D (where V_D is daily volume)
 * - Normalized impact: I_norm = delta_p / sigma_D (where sigma_D is daily volatility)
 * - Power law: I(Q) = c * Q^delta
 * - Linear regression in log space: log(I) = log(c) + delta * log(Q)
 * - Standard error: SE(delta) = sqrt(MSE / variance(log(Q)))
 * 
 * Parameters:
 * - minBinSize_: Minimum orders per bin for binning (default: 10)
 * - numBins_: Number of bins for logarithmic binning (default: 20)
 * - confidenceThreshold_: Minimum confidence for results (default: 0.5)
 * 
 * Limitations:
 * - Order flow simulation is simplified (based on K-line price movement)
 * - Metaorder identification is basic (only considers order direction)
 * - Requires sufficient data (typically 50+ K-line records)
 */
class PriceImpactAnalysis : public QObject {
    Q_OBJECT

public:
    explicit PriceImpactAnalysis(QObject *parent = nullptr);
    ~PriceImpactAnalysis();

    /**
     * @brief Execute price impact analysis
     * @param stockData Stock data containing K-line history
     * @param minOrdersPerBin Minimum orders per bin (unused, kept for compatibility)
     * @return Analysis result with power law fit and statistics
     */
    PriceImpactAnalysisResult analyze(const StockData& stockData, int minOrdersPerBin = 100);
    
    /**
     * @brief Set minimum bin size
     * @param minSize Minimum orders per bin (10-1000, default: 10)
     */
    void setMinBinSize(int minSize);
    
    /**
     * @brief Set number of bins
     * @param numBins Number of bins (3-100, default: 20)
     */
    void setNumBins(int numBins);
    
    /**
     * @brief Set Monte Carlo iterations (unused, kept for compatibility)
     * @param iterations Number of iterations (10-1000)
     */
    void setMonteCarloIterations(int iterations);
    
    /**
     * @brief Set confidence threshold
     * @param threshold Confidence threshold (0.0-1.0)
     */
    void setConfidenceThreshold(double threshold);
    
    /**
     * @brief Get minimum bin size
     * @return Minimum bin size value
     */
    int getMinBinSize() const;
    
    /**
     * @brief Get number of bins
     * @return Number of bins value
     */
    int getNumBins() const;
    
    /**
     * @brief Get Monte Carlo iterations
     * @return Number of iterations
     */
    int getMonteCarloIterations() const;
    
    /**
     * @brief Get confidence threshold
     * @return Confidence threshold value
     */
    double getConfidenceThreshold() const;

signals:
    void analysisCompleted(const PriceImpactAnalysisResult& result);
    void analysisProgress(int current, int total);

private:
    // Analysis parameters
    int minBinSize_;           // Minimum orders per bin (default 100)
    int numBins_;              // Number of bins for binning (default 20)
    int monteCarloIterations_; // Number of MC iterations for error estimation
    double confidenceThreshold_; // Confidence threshold
    
    // Helper methods
    QVector<MarketOrder> convertKLineToOrders(const QVector<StockKLine>& klineData) const;
    QVector<MetaOrder> identifyMetaOrders(const QVector<MarketOrder>& orders) const;
    void computePriceImpacts(QVector<MetaOrder>& metaorders, const QVector<StockKLine>& klineData) const;
    void normalizeImpacts(QVector<MetaOrder>& metaorders, double V_D, double sigma_D) const;
    QVector<BinAverage> binAverages(const QVector<MetaOrder>& metaorders) const;
    PowerLawFit fitPowerLaw(const QVector<BinAverage>& bins) const;
    double estimateDeltaError(const QVector<MarketOrder>& orders, 
                              const QVector<StockKLine>& klineData,
                              double V_D, double sigma_D) const;
    
    // Statistical calculations
    double calculateDailyVolume(const QVector<StockKLine>& klineData) const;
    double calculateDailyVolatility(const QVector<StockKLine>& klineData) const;
    QString generateSummary(const PriceImpactAnalysisResult& result) const;
};

