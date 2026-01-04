#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include "StockData.h"
#include "TechnicalIndicators.h"

// ML prediction result
struct MLPredictionResult {
    QString modelName;
    QDateTime predictionDate;
    double predictedPrice;
    double confidence;      // 0.0-1.0
    QVector<double> features; // Input features used
    QString summary;
    
    MLPredictionResult() : predictedPrice(0.0), confidence(0.0) {}
};

// Feature extraction result
struct FeatureVector {
    QDateTime date;
    QVector<double> features;  // OHLCV derived features
    double target;           // Target value (next day close price)
    
    FeatureVector() : target(0.0) {}
};

/**
 * @brief Machine Learning Predictor
 * 
 * Implements simplified ML models for stock price prediction:
 * - Linear Regression
 * - Simple Neural Network (simplified)
 * - Feature extraction from OHLCV data
 * 
 * Note: Full ML implementation would require external libraries.
 * This is a simplified version using basic statistical methods.
 */
class MLPredictor : public QObject {
    Q_OBJECT

public:
    explicit MLPredictor(QObject *parent = nullptr);
    ~MLPredictor();

    /**
     * @brief Extract features from OHLCV data
     * @param klineData K-line data
     * @param lookbackPeriod Number of days to look back
     * @return Vector of feature vectors
     */
    QVector<FeatureVector> extractFeatures(const QVector<StockKLine>& klineData, int lookbackPeriod = 20) const;

    /**
     * @brief Linear Regression prediction
     * Uses simple linear regression on extracted features
     * @param klineData Historical K-line data
     * @param predictionDays Number of days to predict
     * @return Prediction results
     */
    QVector<MLPredictionResult> linearRegression(const QVector<StockKLine>& klineData, int predictionDays = 30);

    /**
     * @brief Simple moving average based prediction
     * Uses weighted combination of technical indicators
     * @param klineData Historical K-line data
     * @param predictionDays Number of days to predict
     * @return Prediction results
     */
    QVector<MLPredictionResult> movingAveragePrediction(const QVector<StockKLine>& klineData, int predictionDays = 30);

signals:
    void predictionProgress(int current, int total);
    void predictionCompleted(const QVector<MLPredictionResult>& results);

private:
    TechnicalIndicators* indicators_;
    
    // Helper methods
    double calculateFeatureMean(const QVector<FeatureVector>& features, int featureIndex) const;
    double calculateFeatureStdDev(const QVector<FeatureVector>& features, int featureIndex) const;
    QVector<double> normalizeFeatures(const QVector<double>& features, 
                                     const QVector<double>& means,
                                     const QVector<double>& stdDevs) const;
};

