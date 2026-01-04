#include "GravityModelAnalysis.h"
#include <QDebug>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <numeric>

static QString formatPrice(double price) {
    if (price >= 1000) {
        return QString::number(price, 'f', 2);
    } else if (price >= 1) {
        return QString::number(price, 'f', 2);
    } else {
        return QString::number(price, 'f', 3);
    }
}

GravityModelAnalysis::GravityModelAnalysis(QObject *parent)
    : QObject(parent)
    , gravityConstant_(1.0)
    , priceMassFactor_(1.0)
    , volumeMassFactor_(0.5)
    , timeDistanceFactor_(1.0)
    , confidenceThreshold_(0.5)
{
}

GravityModelAnalysis::~GravityModelAnalysis() {
}

void GravityModelAnalysis::setGravityConstant(double constant) {
    gravityConstant_ = qMax(0.1, constant);
}

void GravityModelAnalysis::setPriceMassFactor(double factor) {
    priceMassFactor_ = qMax(0.1, factor);
}

void GravityModelAnalysis::setVolumeMassFactor(double factor) {
    volumeMassFactor_ = qMax(0.1, factor);
}

void GravityModelAnalysis::setTimeDistanceFactor(double factor) {
    timeDistanceFactor_ = qMax(0.1, factor);
}

void GravityModelAnalysis::setConfidenceThreshold(double threshold) {
    confidenceThreshold_ = qBound(0.0, threshold, 1.0);
}

double GravityModelAnalysis::getGravityConstant() const {
    return gravityConstant_;
}

double GravityModelAnalysis::getPriceMassFactor() const {
    return priceMassFactor_;
}

double GravityModelAnalysis::getVolumeMassFactor() const {
    return volumeMassFactor_;
}

double GravityModelAnalysis::getTimeDistanceFactor() const {
    return timeDistanceFactor_;
}

double GravityModelAnalysis::getConfidenceThreshold() const {
    return confidenceThreshold_;
}

double GravityModelAnalysis::calculatePriceMass(const QVector<StockKLine>& klineData, int index) const {
    if (index < 0 || index >= klineData.size()) {
        return 0.0;
    }
    
    // Price "mass" = weighted average of price components
    const StockKLine& kline = klineData[index];
    double priceMass = (kline.open + kline.high + kline.low + kline.close) / 4.0;
    
    // Apply factor
    return priceMass * priceMassFactor_;
}

double GravityModelAnalysis::calculateVolumeMass(const QVector<StockKLine>& klineData, int index) const {
    if (index < 0 || index >= klineData.size()) {
        return 0.0;
    }
    
    // Volume "mass" = normalized volume
    const StockKLine& kline = klineData[index];
    
    // Validate volume
    if (!std::isfinite(kline.volume) || kline.volume < 0.0) {
        return 0.0;
    }
    
    // Calculate average volume for normalization
    double avgVolume = 0.0;
    int lookback = qMin(20, klineData.size());
    int validCount = 0;
    for (int i = qMax(0, index - lookback + 1); i <= index; ++i) {
        if (std::isfinite(klineData[i].volume) && klineData[i].volume >= 0.0) {
            avgVolume += klineData[i].volume;
            validCount++;
        }
    }
    
    if (validCount == 0 || lookback == 0) {
        return 0.0;  // No valid data
    }
    
    avgVolume /= validCount;
    
    // Validate average volume
    if (!std::isfinite(avgVolume) || avgVolume < 0.0) {
        return 0.0;
    }
    
    // Normalize volume (avoid division by zero)
    double normalizedVolume = avgVolume > 1e-10 ? kline.volume / avgVolume : 1.0;
    
    // Validate normalized volume
    if (!std::isfinite(normalizedVolume) || normalizedVolume < 0.0) {
        return 0.0;
    }
    
    double result = normalizedVolume * volumeMassFactor_;
    
    // Final validation
    if (!std::isfinite(result) || result < 0.0) {
        return 0.0;
    }
    
    return result;
}

double GravityModelAnalysis::calculateTimeDistance(int days) const {
    // Time distance: F_ij = G * (M_i * M_j) / D_ij
    // D_ij increases with time, so gravity effect decreases
    // Use exponential decay: D = e^(alpha * days)
    double alpha = 0.1 * timeDistanceFactor_;
    return std::exp(alpha * days);
}

double GravityModelAnalysis::calculatePriceGravity(const QVector<StockKLine>& klineData, int currentIndex, int futureDays) const {
    // Input validation
    if (currentIndex < 0 || currentIndex >= klineData.size()) {
        qWarning() << "calculatePriceGravity: Invalid currentIndex:" << currentIndex;
        return 0.0;
    }
    if (futureDays < 0 || futureDays > 365) {
        qWarning() << "calculatePriceGravity: Invalid futureDays:" << futureDays;
        return klineData[currentIndex].close;
    }
    
    // Calculate "mass" at current point
    // Mass represents the "importance" or "influence" of a data point
    double currentPriceMass = calculatePriceMass(klineData, currentIndex);
    double currentVolumeMass = calculateVolumeMass(klineData, currentIndex);
    
    // Validate masses
    if (!std::isfinite(currentPriceMass) || currentPriceMass <= 0.0) {
        qWarning() << "calculatePriceGravity: Invalid currentPriceMass:" << currentPriceMass;
        return klineData[currentIndex].close;
    }
    if (!std::isfinite(currentVolumeMass) || currentVolumeMass < 0.0) {
        currentVolumeMass = 0.0;  // Volume can be zero, but not negative
    }
    
    // Look back to find historical "mass" points
    // Formula: F_ij = G * (M_i * M_j) / D_ij
    // where F_ij is the gravitational force, M_i and M_j are masses, D_ij is distance
    double totalGravity = 0.0;
    double totalWeight = 0.0;
    
    int lookback = qMin(30, currentIndex);
    for (int i = qMax(0, currentIndex - lookback); i < currentIndex; ++i) {
        double historicalPriceMass = calculatePriceMass(klineData, i);
        double historicalVolumeMass = calculateVolumeMass(klineData, i);
        
        // Validate historical masses
        if (!std::isfinite(historicalPriceMass) || historicalPriceMass <= 0.0) continue;
        if (!std::isfinite(historicalVolumeMass) || historicalVolumeMass < 0.0) {
            historicalVolumeMass = 0.0;
        }
        
        // Time distance from historical point to future point
        // D_ij increases with time, so gravity effect decreases
        int timeGap = (currentIndex - i) + futureDays;
        if (timeGap < 0) continue;  // Safety check
        
        double distance = calculateTimeDistance(timeGap);
        if (!std::isfinite(distance) || distance <= 0.0) continue;  // Safety check
        
        // Gravity effect: F = G * (M_i * M_j) / D
        // Price gravity: based on price "mass"
        double gravity = gravityConstant_ * (currentPriceMass * historicalPriceMass) / distance;
        
        // Volume gravity: based on volume "mass"
        double volumeGravity = gravityConstant_ * (currentVolumeMass * historicalVolumeMass) / distance;
        
        // Validate gravity calculations
        if (!std::isfinite(gravity) || gravity < 0.0) gravity = 0.0;
        if (!std::isfinite(volumeGravity) || volumeGravity < 0.0) volumeGravity = 0.0;
        
        // Combined effect: average of price and volume gravity
        double combinedGravity = (gravity + volumeGravity) / 2.0;
        if (!std::isfinite(combinedGravity) || combinedGravity < 0.0) continue;
        
        // Weight by recency (more recent data has more weight)
        // Formula: recency_weight = 1 / (time_gap + 1)
        // This gives more weight to recent data points
        double recencyWeight = 1.0 / (currentIndex - i + 1);
        if (!std::isfinite(recencyWeight) || recencyWeight <= 0.0) continue;
        
        // Validate historical price
        if (klineData[i].close <= 0.0 || !std::isfinite(klineData[i].close)) continue;
        
        totalGravity += combinedGravity * recencyWeight * klineData[i].close;
        totalWeight += combinedGravity * recencyWeight;
    }
    
    if (totalWeight > 0 && std::isfinite(totalWeight)) {
        double result = totalGravity / totalWeight;
        if (std::isfinite(result) && result > 0.0) {
            return result;
        }
    }
    
    // Fallback to current price
    return klineData[currentIndex].close;
}

double GravityModelAnalysis::calculateVolumeGravity(const QVector<StockKLine>& klineData, int currentIndex, int futureDays) const {
    if (currentIndex < 0 || currentIndex >= klineData.size()) {
        return 0.0;
    }
    
    // Validate futureDays
    if (futureDays < 0 || futureDays > 365 || !std::isfinite(futureDays)) {
        qWarning() << "calculateVolumeGravity: Invalid futureDays:" << futureDays;
        return klineData[currentIndex].volume;
    }
    
    double currentVolumeMass = calculateVolumeMass(klineData, currentIndex);
    
    // Validate current volume mass
    if (!std::isfinite(currentVolumeMass) || currentVolumeMass < 0.0) {
        qWarning() << "calculateVolumeGravity: Invalid currentVolumeMass:" << currentVolumeMass;
        currentVolumeMass = 0.0;
    }
    
    double totalGravity = 0.0;
    double totalWeight = 0.0;
    
    int lookback = qMin(30, currentIndex);
    for (int i = qMax(0, currentIndex - lookback); i < currentIndex; ++i) {
        double historicalVolumeMass = calculateVolumeMass(klineData, i);
        
        // Validate historical volume mass
        if (!std::isfinite(historicalVolumeMass) || historicalVolumeMass < 0.0) {
            historicalVolumeMass = 0.0;
        }
        
        int timeGap = (currentIndex - i) + futureDays;
        if (timeGap < 0) continue;  // Safety check
        
        double distance = calculateTimeDistance(timeGap);
        if (!std::isfinite(distance) || distance <= 0.0) continue;
        
        // Validate gravity constant
        if (!std::isfinite(gravityConstant_) || gravityConstant_ <= 0.0) continue;
        
        double gravity = gravityConstant_ * (currentVolumeMass * historicalVolumeMass) / distance;
        
        // Validate gravity calculation
        if (!std::isfinite(gravity) || gravity < 0.0) continue;
        
        double recencyWeight = 1.0 / (currentIndex - i + 1);
        if (!std::isfinite(recencyWeight) || recencyWeight <= 0.0) continue;
        
        // Validate volume
        if (!std::isfinite(klineData[i].volume) || klineData[i].volume < 0.0) continue;
        
        double weightedGravity = gravity * recencyWeight;
        if (!std::isfinite(weightedGravity)) continue;
        
        totalGravity += weightedGravity * klineData[i].volume;
        totalWeight += weightedGravity;
    }
    
    if (totalWeight > 0 && std::isfinite(totalWeight)) {
        double result = totalGravity / totalWeight;
        if (std::isfinite(result) && result >= 0.0) {
            return result;
        }
    }
    
    // Fallback to current volume
    double fallback = klineData[currentIndex].volume;
    if (!std::isfinite(fallback) || fallback < 0.0) {
        return 0.0;
    }
    return fallback;
}

double GravityModelAnalysis::calculateTrend(const QVector<StockKLine>& klineData) const {
    if (klineData.size() < 2) {
        return 0.0;
    }
    
    int days = qMin(20, klineData.size());
    double sumChange = 0.0;
    int count = 0;
    
    for (int i = klineData.size() - days; i < klineData.size() - 1; ++i) {
        if (i >= 0 && i + 1 < klineData.size()) {
            double change = (klineData[i + 1].close - klineData[i].close) / klineData[i].close;
            sumChange += change;
            count++;
        }
    }
    
    if (count == 0) return 0.0;
    return sumChange / count;
}

double GravityModelAnalysis::calculateVolatility(const QVector<StockKLine>& klineData) const {
    if (klineData.size() < 2) {
        return 0.0;
    }
    
    int days = qMin(20, klineData.size());
    QVector<double> returns;
    
    for (int i = klineData.size() - days; i < klineData.size() - 1; ++i) {
        if (i >= 0 && i + 1 < klineData.size() && klineData[i].close > 0) {
            double ret = (klineData[i + 1].close - klineData[i].close) / klineData[i].close;
            returns.append(ret);
        }
    }
    
    if (returns.isEmpty()) return 0.0;
    
    double mean = std::accumulate(returns.begin(), returns.end(), 0.0) / returns.size();
    double variance = 0.0;
    for (double ret : returns) {
        variance += (ret - mean) * (ret - mean);
    }
    variance /= returns.size();
    
    return std::sqrt(variance);
}

QVector<GravityAnalysisPoint> GravityModelAnalysis::generatePredictions(
    const QVector<StockKLine>& klineData, int days) const {
    
    QVector<GravityAnalysisPoint> predictions;
    
    // Input validation
    if (klineData.isEmpty()) {
        return predictions;
    }
    
    if (days <= 0 || days > 365) {
        qWarning() << "generatePredictions: Invalid days parameter:" << days;
        return predictions;
    }
    
    const StockKLine& lastKline = klineData.last();
    int lastIndex = klineData.size() - 1;
    double currentPrice = lastKline.close;
    
    // Validate current price
    if (currentPrice <= 0.0 || !std::isfinite(currentPrice)) {
        qWarning() << "generatePredictions: Invalid current price:" << currentPrice;
        return predictions;
    }
    
    double trend = calculateTrend(klineData);
    double volatility = calculateVolatility(klineData);
    
    // Validate trend and volatility
    if (!std::isfinite(trend) || std::abs(trend) > 1.0) {
        qWarning() << "generatePredictions: Invalid trend:" << trend << ", clamping to [-0.1, 0.1]";
        trend = qBound(-0.1, trend, 0.1);
    }
    if (!std::isfinite(volatility) || volatility < 0.0 || volatility > 1.0) {
        qWarning() << "generatePredictions: Invalid volatility:" << volatility << ", using default 0.02";
        volatility = 0.02;
    }
    
    for (int i = 1; i <= days; ++i) {
        GravityAnalysisPoint point;
        point.dateTime = lastKline.dateTime.addDays(i);
        point.price = currentPrice;
        
        // Calculate gravity-based prediction
        // Formula: F_ij = G * (M_i * M_j) / D_ij
        // where M_i, M_j are "masses" (price/volume), D_ij is time distance
        double gravityPrice = calculatePriceGravity(klineData, lastIndex, i);
        double gravityVolume = calculateVolumeGravity(klineData, lastIndex, i);
        
        // Validate gravity calculations
        if (!std::isfinite(gravityPrice) || gravityPrice <= 0.0) {
            qWarning() << "generatePredictions: Invalid gravityPrice for day" << i << ":" << gravityPrice;
            gravityPrice = currentPrice;  // Fallback
        }
        if (!std::isfinite(gravityVolume) || gravityVolume < 0.0) {
            gravityVolume = 0.0;  // Fallback
        }
        
        // Combine with trend
        // Formula: trend_effect = price * trend * t * scaling_factor
        // scaling_factor = 0.01 converts trend (as fraction) to percentage effect
        double trendEffect = currentPrice * trend * i * 0.01;
        trendEffect = qBound(-currentPrice * 0.5, trendEffect, currentPrice * 1.0);  // Limit to reasonable range
        double predictedPrice = gravityPrice + trendEffect;
        
        // Apply volatility adjustment (deterministic component for uncertainty)
        // Formula: volatility_effect = volatility * price * sqrt(t) * factor
        // Use sqrt(i) scaling as uncertainty grows with time horizon (standard in finance)
        // Factor 0.3 is a conservative scaling factor
        double volatilityAdjustment = 0.0;
        // Validate inputs before sqrt calculation
        if (std::isfinite(volatility) && volatility >= 0.0 && 
            std::isfinite(currentPrice) && currentPrice > 0.0 && i > 0) {
            double sqrtValue = std::sqrt(static_cast<double>(i));
            if (std::isfinite(sqrtValue) && sqrtValue > 0.0) {
                volatilityAdjustment = volatility * currentPrice * sqrtValue * 0.3;
                // Validate result
                if (!std::isfinite(volatilityAdjustment)) {
                    volatilityAdjustment = 0.0;
                }
            }
        }
        
        // Apply adjustment based on trend direction (deterministic, not random)
        // This ensures reproducible results while accounting for volatility
        double adjustmentFactor = (trend > 0 ? 0.5 : (trend < 0 ? -0.5 : 0.0));
        predictedPrice += adjustmentFactor * volatilityAdjustment;
        
        // Validate and clamp predicted price
        if (!std::isfinite(predictedPrice) || predictedPrice <= 0.0) {
            qWarning() << "generatePredictions: Invalid predictedPrice for day" << i << ":" << predictedPrice;
            predictedPrice = currentPrice;  // Fallback
        }
        point.predictedPrice = qBound(currentPrice * 0.01, predictedPrice, currentPrice * 10.0);
        point.predictedVolume = qMax(0.0, gravityVolume);
        
        // Calculate confidence based on data quality and volatility
        // Formula: confidence = data_quality * volatility_penalty * threshold
        // data_quality: increases with more data (capped at 1.0 for 100+ data points)
        // volatility_penalty: decreases with higher volatility (max penalty at volatility > 0.1)
        double dataQuality = qMin(1.0, klineData.size() / 100.0);
        double volatilityPenalty = qMax(0.0, 1.0 - volatility * 10.0);
        point.confidence = dataQuality * volatilityPenalty * confidenceThreshold_;
        point.confidence = qBound(0.0, point.confidence, 1.0);
        
        point.description = QString("第%1天: 预测价格 %2, 预测成交量 %3, 置信度 %4%%")
            .arg(i)
            .arg(formatPrice(point.predictedPrice))
            .arg(QString::number(point.predictedVolume, 'f', 0))
            .arg(QString::number(point.confidence * 100, 'f', 1));
        
        predictions.append(point);
    }
    
    return predictions;
}

QString GravityModelAnalysis::generateSummary(const GravityModelAnalysisResult& result) const {
    if (result.predictionPoints.isEmpty()) {
        return "<html><body><p style='color: #ff4444;'>错误: 未能生成预测数据。</p></body></html>";
    }
    
    QString summary;
    
    // HTML格式的样式
    summary += "<html><head><style>";
    summary += "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }";
    summary += "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }";
    summary += "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }";
    summary += "h3 { color: #8ac8ff; font-size: 10pt; margin: 6px 0; }";
    summary += "table { border-collapse: collapse; width: 100%; margin: 8px 0; }";
    summary += "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }";
    summary += "td { padding: 5px; border: 1px solid #444; }";
    summary += "tr:nth-child(even) { background: #252525; }";
    summary += ".positive { color: #ff4444; font-weight: bold; }";
    summary += ".negative { color: #44ff44; font-weight: bold; }";
    summary += ".neutral { color: #ffaa44; font-weight: bold; }";
    summary += ".highlight { color: #4a9eff; font-weight: bold; }";
    summary += ".info { color: #aaa; font-size: 8pt; }";
    summary += "</style></head><body>";
    
    summary += "<h1>重力模型分析结果</h1>";
    summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
               .arg(result.stockCode)
               .arg(result.analysisTime.toString("yyyy-MM-dd hh:mm:ss"));
    
    // 模型参数 - 使用表格
    summary += "<h2>模型参数</h2>";
    summary += "<table><tr><th>参数</th><th>数值</th><th>说明</th></tr>";
    summary += QString("<tr><td>重力常数 (G)</td><td><span class='highlight'>%1</span></td><td class='info'>控制价格和成交量相互作用的强度</td></tr>")
               .arg(QString::number(result.gravityConstant, 'f', 4));
    summary += QString("<tr><td>价格质量因子</td><td><span class='highlight'>%1</span></td><td class='info'>价格对引力的影响权重</td></tr>")
               .arg(QString::number(result.priceMass, 'f', 2));
    summary += QString("<tr><td>成交量质量因子</td><td><span class='highlight'>%1</span></td><td class='info'>成交量对引力的影响权重</td></tr>")
               .arg(QString::number(result.volumeMass, 'f', 2));
    summary += QString("<tr><td>时间距离因子</td><td><span class='highlight'>%1</span></td><td class='info'>时间对预测的影响衰减系数</td></tr>")
               .arg(QString::number(result.timeDistance, 'f', 4));
    summary += "</table>";
    
    // 趋势分析 - 使用表格
    summary += "<h2>趋势分析</h2>";
    double trend = result.trendDirection;
    QString trendColor = "neutral";
    QString trendText = "横盘整理";
    QString trendDesc = "价格和成交量处于平衡状态，缺乏明确的方向性。";
    
    if (trend > 0.001) {
        trendColor = "positive";
        trendText = "上涨趋势";
        trendDesc = "价格和成交量的相互作用显示上涨动能，未来可能继续上涨。";
    } else if (trend < -0.001) {
        trendColor = "negative";
        trendText = "下跌趋势";
        trendDesc = "价格和成交量的相互作用显示下跌压力，未来可能继续下跌。";
    }
    
    summary += QString("<table><tr><th>指标</th><th>数值</th></tr>");
    summary += QString("<tr><td>趋势方向</td><td><span class='%1'>%2</span></td></tr>")
               .arg(trendColor).arg(trendText);
    summary += QString("<tr><td>趋势强度</td><td><span class='%1'>%2%%</span></td></tr>")
               .arg(trendColor)
               .arg(QString::number(std::abs(trend) * 100, 'f', 2));
    summary += QString("<tr><td>整体置信度</td><td><span class='highlight'>%1%%</span></td></tr>")
               .arg(QString::number(result.confidence * 100, 'f', 1));
    summary += "</table>";
    summary += QString("<p class='info'>%1</p>").arg(trendDesc);
    
    const GravityAnalysisPoint& firstPrediction = result.predictionPoints.first();
    const GravityAnalysisPoint& lastPrediction = result.predictionPoints.last();
    
    // 价格预测 - 使用表格
    summary += "<h2>价格预测</h2>";
    double priceChange = lastPrediction.predictedPrice - firstPrediction.price;
    double priceChangePercent = firstPrediction.price > 0 ? 
        (priceChange / firstPrediction.price) * 100.0 : 0.0;
    
    QString changeColor = priceChangePercent > 0 ? "positive" : (priceChangePercent < 0 ? "negative" : "neutral");
    QString changeSign = priceChangePercent > 0 ? "+" : "";
    
    summary += "<table><tr><th>指标</th><th>数值</th></tr>";
    summary += QString("<tr><td>当前价格</td><td><span class='highlight'>%1</span></td></tr>")
               .arg(formatPrice(firstPrediction.price));
    summary += QString("<tr><td>第1天预测价格</td><td><span class='highlight'>%1</span> (置信度: %2%%)</td></tr>")
               .arg(formatPrice(firstPrediction.predictedPrice))
               .arg(QString::number(firstPrediction.confidence * 100, 'f', 1));
    summary += QString("<tr><td>第%1天预测价格</td><td><span class='highlight'>%2</span> (置信度: %3%%)</td></tr>")
               .arg(result.predictionPoints.size())
               .arg(formatPrice(lastPrediction.predictedPrice))
               .arg(QString::number(lastPrediction.confidence * 100, 'f', 1));
    summary += QString("<tr><td>预期价格变化</td><td><span class='%1'>%2%3 (%4%5%%)</span></td></tr>")
               .arg(changeColor)
               .arg(changeSign)
               .arg(formatPrice(priceChange))
               .arg(changeSign)
               .arg(QString::number(priceChangePercent, 'f', 2));
    summary += "</table>";
    
    // 成交量预测
    if (lastPrediction.predictedVolume > 0) {
        summary += "<h3>成交量预测</h3>";
        summary += QString("<table><tr><th>天数</th><th>预测成交量</th></tr>");
        summary += QString("<tr><td>第%1天</td><td><span class='highlight'>%2</span></td></tr>")
                   .arg(result.predictionPoints.size())
                   .arg(QString::number(lastPrediction.predictedVolume, 'f', 0));
        summary += "</table>";
    }
    
    // 详细预测（显示前10天）- 使用表格
    summary += "<h3>详细预测（前10天）</h3>";
    summary += "<table><tr><th>天数</th><th>预测价格</th><th>置信度</th></tr>";
    int showCount = qMin(10, result.predictionPoints.size());
    for (int i = 0; i < showCount; ++i) {
        const GravityAnalysisPoint& point = result.predictionPoints[i];
        summary += QString("<tr><td>第%1天</td><td><span class='highlight'>%2</span></td><td>%3%%</td></tr>")
                   .arg(i + 1)
                   .arg(formatPrice(point.predictedPrice))
                   .arg(QString::number(point.confidence * 100, 'f', 1));
    }
    if (result.predictionPoints.size() > showCount) {
        summary += QString("<tr><td colspan='3' class='info'>... 还有 %1 天的预测数据</td></tr>")
                   .arg(result.predictionPoints.size() - showCount);
    }
    summary += "</table>";
    
    // 综合分析结论
    summary += "<h2>综合分析结论</h2>";
    
    QString qualityColor = result.confidence > 0.7 ? "positive" : (result.confidence > 0.4 ? "neutral" : "negative");
    QString qualityText = result.confidence > 0.7 ? "高" : (result.confidence > 0.4 ? "中等" : "低");
    QString qualityDesc = result.confidence > 0.7 ? "重力模型参数拟合良好，预测结果较为可靠" :
                         (result.confidence > 0.4 ? "模型参数拟合一般，预测结果仅供参考" : "模型参数拟合较差，建议增加数据量或检查数据质量");
    
    summary += QString("<table><tr><th>指标</th><th>评价</th></tr>");
    summary += QString("<tr><td>分析质量</td><td><span class='%1'>%2</span></td></tr>")
               .arg(qualityColor).arg(qualityText);
    summary += QString("<tr><td colspan='2' class='info'>%1</td></tr>").arg(qualityDesc);
    summary += "</table>";
    
    // 投资建议
    summary += "<h2>投资建议</h2><ul>";
    if (priceChangePercent > 5.0) {
        summary += QString("<li>模型预测未来<span class='highlight'>%1</span>天可能<span class='positive'>上涨%2%%</span>，可考虑适当买入。</li>")
                   .arg(result.predictionPoints.size())
                   .arg(QString::number(priceChangePercent, 'f', 2));
        summary += "<li>注意控制仓位，设置止损位。</li>";
    } else if (priceChangePercent < -5.0) {
        summary += QString("<li>模型预测未来<span class='highlight'>%1</span>天可能<span class='negative'>下跌%2%%</span>，建议谨慎操作或考虑减仓。</li>")
                   .arg(result.predictionPoints.size())
                   .arg(QString::number(std::abs(priceChangePercent), 'f', 2));
        summary += "<li>关注市场变化，及时调整策略。</li>";
    } else {
        summary += QString("<li>模型预测未来<span class='highlight'>%1</span>天价格变化幅度较小（<span class='neutral'>%2%%</span>），建议观望。</li>")
                   .arg(result.predictionPoints.size())
                   .arg(QString::number(std::abs(priceChangePercent), 'f', 2));
        summary += "<li>等待更明确的趋势信号。</li>";
    }
    summary += "<li class='info'>重力模型基于历史数据的统计规律，实际市场可能受多种因素影响。</li>";
    summary += "<li class='info'>以上分析仅供参考，投资有风险，决策需谨慎。</li></ul>";
    
    summary += "</body></html>";
    return summary;
}

GravityModelAnalysisResult GravityModelAnalysis::analyze(const StockData& stockData, int predictionDays) {
    GravityModelAnalysisResult result;
    
    // Input validation: predictionDays
    if (predictionDays <= 0 || predictionDays > 365) {
        result.summary = QString("错误: 预测天数无效 (%1)，应在1-365之间").arg(predictionDays);
        return result;
    }
    
    // Input validation: model parameters
    if (gravityConstant_ <= 0.0 || !std::isfinite(gravityConstant_)) {
        result.summary = QString("错误: 重力常数无效 (%1)").arg(gravityConstant_);
        return result;
    }
    if (priceMassFactor_ <= 0.0 || !std::isfinite(priceMassFactor_)) {
        result.summary = QString("错误: 价格质量因子无效 (%1)").arg(priceMassFactor_);
        return result;
    }
    if (volumeMassFactor_ <= 0.0 || !std::isfinite(volumeMassFactor_)) {
        result.summary = QString("错误: 成交量质量因子无效 (%1)").arg(volumeMassFactor_);
        return result;
    }
    if (timeDistanceFactor_ <= 0.0 || !std::isfinite(timeDistanceFactor_)) {
        result.summary = QString("错误: 时间距离因子无效 (%1)").arg(timeDistanceFactor_);
        return result;
    }
    if (confidenceThreshold_ < 0.0 || confidenceThreshold_ > 1.0) {
        result.summary = QString("错误: 置信度阈值无效 (%1)，应在0.0-1.0之间").arg(confidenceThreshold_);
        return result;
    }
    
    QVector<StockKLine> klineData = stockData.getKLineData();
    if (klineData.isEmpty()) {
        result.summary = "错误: 没有可用的K线数据";
        return result;
    }
    
    // Input validation: minimum data requirement
    if (klineData.size() < 10) {
        result.summary = QString("错误: K线数据不足 (%1条)，至少需要10条数据").arg(klineData.size());
        return result;
    }
    
    StockInfo info = stockData.getStockInfo();
    result.stockCode = info.code.isEmpty() ? "UNKNOWN" : info.code;
    result.analysisTime = QDateTime::currentDateTime();
    
    // Set gravity model parameters
    result.gravityConstant = gravityConstant_;
    
    // Calculate average price and volume "mass"
    double totalPrice = 0.0;
    double totalVolume = 0.0;
    int count = qMin(30, klineData.size());
    for (int i = klineData.size() - count; i < klineData.size(); ++i) {
        if (i >= 0) {
            totalPrice += klineData[i].close;
            totalVolume += klineData[i].volume;
        }
    }
    result.priceMass = count > 0 ? (totalPrice / count) * priceMassFactor_ : 0.0;
    result.volumeMass = count > 0 ? (totalVolume / count) * volumeMassFactor_ : 0.0;
    result.timeDistance = timeDistanceFactor_;
    
    // Calculate trend
    result.trendDirection = calculateTrend(klineData);
    
    // Generate predictions
    result.predictionPoints = generatePredictions(klineData, predictionDays);
    
    // Calculate overall confidence
    double totalConfidence = 0.0;
    int confidenceCount = 0;
    for (const GravityAnalysisPoint& point : result.predictionPoints) {
        totalConfidence += point.confidence;
        confidenceCount++;
    }
    result.confidence = confidenceCount > 0 ? (totalConfidence / confidenceCount) : 0.0;
    
    // Generate summary
    result.summary = generateSummary(result);
    
    return result;
}

QJsonObject GravityModelAnalysisResult::toJson() const {
    QJsonObject obj;
    obj["stockCode"] = stockCode;
    obj["analysisTime"] = analysisTime.toString(Qt::ISODate);
    obj["trendDirection"] = trendDirection;
    obj["confidence"] = confidence;
    obj["summary"] = summary;
    obj["gravityConstant"] = gravityConstant;
    obj["priceMass"] = priceMass;
    obj["volumeMass"] = volumeMass;
    obj["timeDistance"] = timeDistance;
    
    QJsonArray pointsArray;
    for (const GravityAnalysisPoint& point : predictionPoints) {
        QJsonObject pointObj;
        pointObj["dateTime"] = point.dateTime.toString(Qt::ISODate);
        pointObj["price"] = point.price;
        pointObj["predictedPrice"] = point.predictedPrice;
        pointObj["predictedVolume"] = point.predictedVolume;
        pointObj["confidence"] = point.confidence;
        pointObj["description"] = point.description;
        pointsArray.append(pointObj);
    }
    obj["predictionPoints"] = pointsArray;
    
    return obj;
}

GravityModelAnalysisResult GravityModelAnalysisResult::fromJson(const QJsonObject& obj) {
    GravityModelAnalysisResult result;
    result.stockCode = obj["stockCode"].toString();
    result.analysisTime = QDateTime::fromString(obj["analysisTime"].toString(), Qt::ISODate);
    result.trendDirection = obj["trendDirection"].toDouble();
    result.confidence = obj["confidence"].toDouble();
    result.summary = obj["summary"].toString();
    result.gravityConstant = obj["gravityConstant"].toDouble();
    result.priceMass = obj["priceMass"].toDouble();
    result.volumeMass = obj["volumeMass"].toDouble();
    result.timeDistance = obj["timeDistance"].toDouble();
    
    QJsonArray pointsArray = obj["predictionPoints"].toArray();
    for (const QJsonValue& value : pointsArray) {
        QJsonObject pointObj = value.toObject();
        GravityAnalysisPoint point;
        point.dateTime = QDateTime::fromString(pointObj["dateTime"].toString(), Qt::ISODate);
        point.price = pointObj["price"].toDouble();
        point.predictedPrice = pointObj["predictedPrice"].toDouble();
        point.predictedVolume = pointObj["predictedVolume"].toDouble();
        point.confidence = pointObj["confidence"].toDouble();
        point.description = pointObj["description"].toString();
        result.predictionPoints.append(point);
    }
    
    return result;
}

