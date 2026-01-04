#include "MLPredictor.h"
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <numeric>

MLPredictor::MLPredictor(QObject *parent)
    : QObject(parent)
    , indicators_(new TechnicalIndicators(this))
{
}

MLPredictor::~MLPredictor() {
}

QVector<FeatureVector> MLPredictor::extractFeatures(const QVector<StockKLine>& klineData, int lookbackPeriod) const {
    QVector<FeatureVector> features;
    
    if (klineData.size() < lookbackPeriod + 1) {
        return features;
    }
    
    // Calculate technical indicators
    QVector<IndicatorResult> sma5 = indicators_->calculateSMA(klineData, 5);
    QVector<IndicatorResult> sma20 = indicators_->calculateSMA(klineData, 20);
    QVector<IndicatorResult> rsi = indicators_->calculateRSI(klineData, 14);
    QVector<IndicatorResult> momentum = indicators_->calculateMomentum(klineData, 10);
    
    // Create maps for quick lookup
    QMap<QDate, double> sma5Map, sma20Map, rsiMap, momentumMap;
    for (const IndicatorResult& res : sma5) {
        sma5Map[res.date.date()] = res.value;
    }
    for (const IndicatorResult& res : sma20) {
        sma20Map[res.date.date()] = res.value;
    }
    for (const IndicatorResult& res : rsi) {
        rsiMap[res.date.date()] = res.value;
    }
    for (const IndicatorResult& res : momentum) {
        momentumMap[res.date.date()] = res.value;
    }
    
    // Extract features for each day
    for (int i = lookbackPeriod; i < klineData.size() - 1; ++i) {
        FeatureVector fv;
        fv.date = klineData[i].dateTime;
        
        // Feature 1-4: OHLC normalized by close price
        double close = klineData[i].close;
        if (close > 0) {
            fv.features.append(klineData[i].open / close);   // Open/Close ratio
            fv.features.append(klineData[i].high / close);   // High/Close ratio
            fv.features.append(klineData[i].low / close);     // Low/Close ratio
            fv.features.append(1.0);                          // Close/Close = 1.0
        } else {
            fv.features.append(1.0);
            fv.features.append(1.0);
            fv.features.append(1.0);
            fv.features.append(1.0);
        }
        
        // Feature 5: Volume normalized by average volume
        double avgVolume = 0.0;
        for (int j = qMax(0, i - 20); j <= i; ++j) {
            avgVolume += klineData[j].volume;
        }
        avgVolume = (i >= 20) ? (avgVolume / 21.0) : klineData[i].volume;
        fv.features.append(avgVolume > 0 ? (klineData[i].volume / avgVolume) : 1.0);
        
        // Feature 6-7: SMA ratios
        QDate currentDate = klineData[i].dateTime.date();
        if (sma5Map.contains(currentDate) && sma20Map.contains(currentDate) && close > 0) {
            fv.features.append(sma5Map[currentDate] / close);
            fv.features.append(sma20Map[currentDate] / close);
        } else {
            fv.features.append(1.0);
            fv.features.append(1.0);
        }
        
        // Feature 8: RSI normalized (0-100 -> 0-1)
        if (rsiMap.contains(currentDate)) {
            fv.features.append(rsiMap[currentDate] / 100.0);
        } else {
            fv.features.append(0.5);  // Default to middle
        }
        
        // Feature 9: Momentum normalized
        if (momentumMap.contains(currentDate)) {
            fv.features.append(momentumMap[currentDate] / 100.0);  // Normalize to -1 to 1 range
        } else {
            fv.features.append(0.0);
        }
        
        // Feature 10: Price change rate
        if (i > 0 && klineData[i - 1].close > 0) {
            double changeRate = (close - klineData[i - 1].close) / klineData[i - 1].close;
            fv.features.append(changeRate);
        } else {
            fv.features.append(0.0);
        }
        
        // Target: next day's close price
        fv.target = klineData[i + 1].close;
        
        features.append(fv);
    }
    
    return features;
}

QVector<MLPredictionResult> MLPredictor::linearRegression(const QVector<StockKLine>& klineData, int predictionDays) {
    QVector<MLPredictionResult> results;
    
    if (klineData.size() < 50) {
        MLPredictionResult error;
        error.modelName = "Linear Regression";
        error.summary = "数据不足，需要至少50条K线数据";
        results.append(error);
        return results;
    }
    
    // Extract features
    QVector<FeatureVector> features = extractFeatures(klineData, 20);
    
    if (features.isEmpty()) {
        MLPredictionResult error;
        error.modelName = "Linear Regression";
        error.summary = "无法提取特征";
        results.append(error);
        return results;
    }
    
    // Calculate feature means and standard deviations for normalization
    int numFeatures = features.first().features.size();
    QVector<double> means(numFeatures, 0.0);
    QVector<double> stdDevs(numFeatures, 0.0);
    
    for (int i = 0; i < numFeatures; ++i) {
        means[i] = calculateFeatureMean(features, i);
        stdDevs[i] = calculateFeatureStdDev(features, i);
    }
    
    // Simple linear regression: y = w0 + w1*x1 + w2*x2 + ... + wn*xn
    // Use gradient descent or least squares (simplified: use average weights)
    // For simplicity, use weighted average of recent features
    const StockKLine& lastKline = klineData.last();
    
    // Extract features for last day
    FeatureVector lastFeatures;
    if (features.size() > 0) {
        lastFeatures = features.last();
    } else {
        // Fallback: create basic features
        lastFeatures.date = lastKline.dateTime;
        double close = lastKline.close;
        if (close > 0) {
            lastFeatures.features.append(lastKline.open / close);
            lastFeatures.features.append(lastKline.high / close);
            lastFeatures.features.append(lastKline.low / close);
            lastFeatures.features.append(1.0);
        } else {
            lastFeatures.features = QVector<double>(4, 1.0);
        }
        // Add other features as zeros
        while (lastFeatures.features.size() < numFeatures) {
            lastFeatures.features.append(0.0);
        }
    }
    
    // Normalize features
    QVector<double> normalizedFeatures = normalizeFeatures(lastFeatures.features, means, stdDevs);
    
    // Simple prediction: weighted combination of features
    // In a real ML model, these weights would be trained
    // Here we use heuristic weights based on feature importance
    QVector<double> weights = {
        0.1,  // Open/Close
        0.1,  // High/Close
        0.1,  // Low/Close
        0.2,  // Close/Close (price level)
        0.15, // Volume
        0.15, // SMA5
        0.1,  // SMA20
        0.05, // RSI
        0.03, // Momentum
        0.02  // Change rate
    };
    
    // Adjust weights to match feature count
    while (weights.size() < normalizedFeatures.size()) {
        weights.append(0.01);
    }
    weights.resize(normalizedFeatures.size());
    
    // Generate predictions
    double basePrice = lastKline.close;
    double trend = 0.0;
    if (klineData.size() >= 20) {
        double recentAvg = 0.0;
        double olderAvg = 0.0;
        for (int i = klineData.size() - 10; i < klineData.size(); ++i) {
            recentAvg += klineData[i].close;
        }
        for (int i = klineData.size() - 20; i < klineData.size() - 10; ++i) {
            olderAvg += klineData[i].close;
        }
        recentAvg /= 10.0;
        olderAvg /= 10.0;
        if (olderAvg > 0) {
            trend = (recentAvg - olderAvg) / olderAvg;
        }
    }
    
    for (int day = 1; day <= predictionDays; ++day) {
        MLPredictionResult result;
        result.modelName = "Linear Regression";
        result.predictionDate = lastKline.dateTime.addDays(day);
        
        // Calculate weighted feature sum
        double weightedSum = 0.0;
        for (int i = 0; i < qMin(normalizedFeatures.size(), weights.size()); ++i) {
            weightedSum += normalizedFeatures[i] * weights[i];
        }
        
        // Predict price: base price adjusted by weighted features and trend
        double featureAdjustment = (weightedSum - 1.0) * 0.1;  // Scale adjustment
        double trendAdjustment = trend * day * 0.5;  // Trend effect over time
        result.predictedPrice = basePrice * (1.0 + featureAdjustment + trendAdjustment);
        
        // Confidence decreases over time
        result.confidence = qBound(0.0, 1.0 - (day * 0.02), 1.0);
        result.features = normalizedFeatures;
        result.summary = QString("基于线性回归模型预测，使用%1个特征").arg(normalizedFeatures.size());
        
        results.append(result);
    }
    
    emit predictionCompleted(results);
    return results;
}

QVector<MLPredictionResult> MLPredictor::movingAveragePrediction(const QVector<StockKLine>& klineData, int predictionDays) {
    QVector<MLPredictionResult> results;
    
    if (klineData.size() < 50) {
        MLPredictionResult error;
        error.modelName = "Moving Average Prediction";
        error.summary = "数据不足，需要至少50条K线数据";
        results.append(error);
        return results;
    }
    
    // Calculate multiple moving averages
    QVector<IndicatorResult> sma5 = indicators_->calculateSMA(klineData, 5);
    QVector<IndicatorResult> sma10 = indicators_->calculateSMA(klineData, 10);
    QVector<IndicatorResult> sma20 = indicators_->calculateSMA(klineData, 20);
    QVector<IndicatorResult> ema12 = indicators_->calculateEMA(klineData, 12);
    
    if (sma5.isEmpty() || sma20.isEmpty()) {
        MLPredictionResult error;
        error.modelName = "Moving Average Prediction";
        error.summary = "无法计算移动平均线";
        results.append(error);
        return results;
    }
    
    // Use weighted combination of MAs for prediction
    const StockKLine& lastKline = klineData.last();
    double currentPrice = lastKline.close;
    
    // Get latest MA values
    double ma5 = sma5.last().value;
    double ma20 = sma20.last().value;
    double ema12Value = ema12.isEmpty() ? currentPrice : ema12.last().value;
    
    // Calculate trend from MA positions
    double shortTermTrend = (ma5 - currentPrice) / currentPrice;
    double longTermTrend = (ma20 - currentPrice) / currentPrice;
    double emaTrend = (ema12Value - currentPrice) / currentPrice;
    
    // Combined trend
    double combinedTrend = (shortTermTrend * 0.4 + longTermTrend * 0.3 + emaTrend * 0.3);
    
    // Generate predictions
    for (int day = 1; day <= predictionDays; ++day) {
        MLPredictionResult result;
        result.modelName = "Moving Average Prediction";
        result.predictionDate = lastKline.dateTime.addDays(day);
        
        // Predict based on MA trend
        result.predictedPrice = currentPrice * (1.0 + combinedTrend * day * 0.1);
        
        // Confidence based on MA alignment
        double confidence = 0.6;
        if ((ma5 > ma20 && currentPrice > ma5) || (ma5 < ma20 && currentPrice < ma5)) {
            confidence = 0.75;  // Strong trend alignment
        }
        result.confidence = qBound(0.0, confidence * (1.0 - day * 0.01), 1.0);
        
        result.features = {ma5 / currentPrice, ma20 / currentPrice, ema12Value / currentPrice};
        result.summary = QString("基于移动平均线组合预测，短期趋势%1，长期趋势%2")
                        .arg(shortTermTrend > 0 ? "上涨" : "下跌")
                        .arg(longTermTrend > 0 ? "上涨" : "下跌");
        
        results.append(result);
    }
    
    emit predictionCompleted(results);
    return results;
}

double MLPredictor::calculateFeatureMean(const QVector<FeatureVector>& features, int featureIndex) const {
    if (features.isEmpty() || featureIndex < 0) return 0.0;
    
    double sum = 0.0;
    int count = 0;
    for (const FeatureVector& fv : features) {
        if (featureIndex < fv.features.size()) {
            sum += fv.features[featureIndex];
            count++;
        }
    }
    
    return count > 0 ? (sum / count) : 0.0;
}

double MLPredictor::calculateFeatureStdDev(const QVector<FeatureVector>& features, int featureIndex) const {
    if (features.isEmpty() || featureIndex < 0) return 1.0;
    
    double mean = calculateFeatureMean(features, featureIndex);
    double variance = 0.0;
    int count = 0;
    
    for (const FeatureVector& fv : features) {
        if (featureIndex < fv.features.size()) {
            double diff = fv.features[featureIndex] - mean;
            variance += diff * diff;
            count++;
        }
    }
    
    if (count <= 1) return 1.0;
    return std::sqrt(variance / count);
}

QVector<double> MLPredictor::normalizeFeatures(const QVector<double>& features,
                                               const QVector<double>& means,
                                               const QVector<double>& stdDevs) const {
    QVector<double> normalized;
    
    for (int i = 0; i < features.size(); ++i) {
        double mean = (i < means.size()) ? means[i] : 0.0;
        double stdDev = (i < stdDevs.size() && stdDevs[i] > 0) ? stdDevs[i] : 1.0;
        normalized.append((features[i] - mean) / stdDev);
    }
    
    return normalized;
}

