#include "SquareRootAnalysis.h"
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <limits>

static QString formatPrice(double price) {
    if (price >= 1000) {
        return QString::number(price, 'f', 2);
    } else if (price >= 1) {
        return QString::number(price, 'f', 2);
    } else {
        return QString::number(price, 'f', 3);
    }
}

SquareRootAnalysis::SquareRootAnalysis(QObject *parent)
    : QObject(parent)
    , basePrice_(0.0)
    , squareRootStep_(1.0)
    , confidenceThreshold_(0.5)
{
}

SquareRootAnalysis::~SquareRootAnalysis() {
}

void SquareRootAnalysis::setBasePrice(double price) {
    basePrice_ = price;
}

void SquareRootAnalysis::setSquareRootStep(double step) {
    squareRootStep_ = qMax(0.1, step);
}

void SquareRootAnalysis::setConfidenceThreshold(double threshold) {
    confidenceThreshold_ = qBound(0.0, threshold, 1.0);
}

double SquareRootAnalysis::getBasePrice() const {
    return basePrice_;
}

double SquareRootAnalysis::getSquareRootStep() const {
    return squareRootStep_;
}

double SquareRootAnalysis::getConfidenceThreshold() const {
    return confidenceThreshold_;
}

double SquareRootAnalysis::calculateSquareRootLevel(double price) const {
    if (price <= 0) return 0.0;
    return std::sqrt(price);
}

double SquareRootAnalysis::calculatePriceFromSquareRoot(double sqrtLevel) const {
    return sqrtLevel * sqrtLevel;
}

QVector<double> SquareRootAnalysis::generateSquareRootLevels(double minPrice, double maxPrice) const {
    QVector<double> levels;
    
    if (minPrice <= 0 || maxPrice <= 0 || minPrice >= maxPrice) {
        return levels;
    }
    
    double minSqrt = std::sqrt(minPrice);
    double maxSqrt = std::sqrt(maxPrice);
    
    // 生成平方根级别
    for (double sqrtLevel = minSqrt; sqrtLevel <= maxSqrt; sqrtLevel += squareRootStep_) {
        double price = calculatePriceFromSquareRoot(sqrtLevel);
        if (price >= minPrice && price <= maxPrice) {
            levels.append(price);
        }
    }
    
    return levels;
}

double SquareRootAnalysis::calculateTrend(const QVector<StockKLine>& klineData) const {
    if (klineData.size() < 2) {
        return 0.0;
    }
    
    // 计算最近N天的平均趋势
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
    
    // Return continuous trend value (daily change rate) instead of discrete -1/0/1
    // This allows more accurate predictions
    double avgChange = sumChange / count;
    return avgChange;
}

double SquareRootAnalysis::calculateSupportStrength(double price, const QVector<StockKLine>& klineData) const {
    // Input validation
    if (klineData.isEmpty() || price <= 0.0) return 0.0;
    
    double tolerance = price * 0.02;  // 2%容差
    if (tolerance <= 0.0) return 0.0;  // Safety check
    
    int touchCount = 0;
    double totalStrength = 0.0;
    
    for (const StockKLine& kline : klineData) {
        // Validate K-line data
        if (kline.low <= 0 || kline.volume < 0) continue;
        
        if (std::abs(kline.low - price) <= tolerance) {
            touchCount++;
            // 计算强度：接近程度和成交量
            // Formula: strength = (1 - distance) * (1 + log10(volume+1)/10)
            // This combines proximity (1-distance) with volume confirmation
            double distance = std::abs(kline.low - price) / tolerance;
            distance = qBound(0.0, distance, 1.0);  // Clamp to [0, 1]
            
            // Volume term: log10(volume+1)/10, bounded to prevent overflow
            double volumeTerm = std::log10(qMax(1.0, kline.volume + 1.0)) / 10.0;
            volumeTerm = qBound(0.0, volumeTerm, 1.0);  // Clamp to [0, 1]
            
            double strength = (1.0 - distance) * (1.0 + volumeTerm);
            totalStrength += qBound(0.0, strength, 1.0);
        }
    }
    
    if (touchCount == 0) return 0.0;
    
    return qBound(0.0, totalStrength / touchCount, 1.0);
}

double SquareRootAnalysis::calculateResistanceStrength(double price, const QVector<StockKLine>& klineData) const {
    // Input validation
    if (klineData.isEmpty() || price <= 0.0) return 0.0;
    
    double tolerance = price * 0.02;  // 2%容差
    if (tolerance <= 0.0) return 0.0;  // Safety check
    
    int touchCount = 0;
    double totalStrength = 0.0;
    
    for (const StockKLine& kline : klineData) {
        // Validate K-line data
        if (kline.high <= 0 || kline.volume < 0) continue;
        
        if (std::abs(kline.high - price) <= tolerance) {
            touchCount++;
            // 计算强度：接近程度和成交量
            // Formula: strength = (1 - distance) * (1 + log10(volume+1)/10)
            double distance = std::abs(kline.high - price) / tolerance;
            distance = qBound(0.0, distance, 1.0);  // Clamp to [0, 1]
            
            // Volume term: log10(volume+1)/10, bounded to prevent overflow
            double volumeTerm = std::log10(qMax(1.0, kline.volume + 1.0)) / 10.0;
            volumeTerm = qBound(0.0, volumeTerm, 1.0);  // Clamp to [0, 1]
            
            double strength = (1.0 - distance) * (1.0 + volumeTerm);
            totalStrength += qBound(0.0, strength, 1.0);
        }
    }
    
    if (touchCount == 0) return 0.0;
    
    return qBound(0.0, totalStrength / touchCount, 1.0);
}

QVector<SupportResistanceLevel> SquareRootAnalysis::findSupportLevels(
    const QVector<double>& levels,
    const QVector<StockKLine>& klineData) const {
    
    QVector<SupportResistanceLevel> supports;
    
    for (double level : levels) {
        double strength = calculateSupportStrength(level, klineData);
        if (strength >= confidenceThreshold_) {
            SupportResistanceLevel support;
            support.price = level;
            support.type = "support";
            support.strength = strength;
            support.description = QString("支撑位: %1 (强度: %2%)")
                                .arg(formatPrice(level))
                                .arg(QString::number(strength * 100, 'f', 1));
            supports.append(support);
        }
    }
    
    // 按强度排序
    std::sort(supports.begin(), supports.end(),
              [](const SupportResistanceLevel& a, const SupportResistanceLevel& b) {
                  return a.strength > b.strength;
              });
    
    return supports;
}

QVector<SupportResistanceLevel> SquareRootAnalysis::findResistanceLevels(
    const QVector<double>& levels,
    const QVector<StockKLine>& klineData) const {
    
    QVector<SupportResistanceLevel> resistances;
    
    for (double level : levels) {
        double strength = calculateResistanceStrength(level, klineData);
        if (strength >= confidenceThreshold_) {
            SupportResistanceLevel resistance;
            resistance.price = level;
            resistance.type = "resistance";
            resistance.strength = strength;
            resistance.description = QString("阻力位: %1 (强度: %2%)")
                                   .arg(formatPrice(level))
                                   .arg(QString::number(strength * 100, 'f', 1));
            resistances.append(resistance);
        }
    }
    
    // 按强度排序
    std::sort(resistances.begin(), resistances.end(),
              [](const SupportResistanceLevel& a, const SupportResistanceLevel& b) {
                  return a.strength > b.strength;
              });
    
    return resistances;
}

QVector<AnalysisPoint> SquareRootAnalysis::generatePredictions(
    const QVector<StockKLine>& klineData,
    const QVector<SupportResistanceLevel>& supports,
    const QVector<SupportResistanceLevel>& resistances,
    int days) const {
    
    QVector<AnalysisPoint> predictions;
    
    // Input validation
    if (klineData.isEmpty()) {
        return predictions;
    }
    
    if (days <= 0 || days > 365) {
        qWarning() << "generatePredictions: Invalid days parameter:" << days;
        return predictions;
    }
    
    const StockKLine& lastKline = klineData.last();
    double currentPrice = lastKline.close;
    
    // Validate current price
    if (currentPrice <= 0.0) {
        qWarning() << "generatePredictions: Invalid current price:" << currentPrice;
        return predictions;
    }
    
    double trend = calculateTrend(klineData);
    
    // Validate trend (should be reasonable daily change rate, typically -0.1 to 0.1)
    if (!std::isfinite(trend) || std::abs(trend) > 1.0) {
        qWarning() << "generatePredictions: Invalid trend value:" << trend << ", clamping to [-0.1, 0.1]";
        trend = qBound(-0.1, trend, 0.1);
    }
    
    // 计算波动率用于调整预测
    // Formula: volatility = sqrt(mean(squared_returns))
    // This is the standard deviation of daily returns
    double volatility = 0.0;
    if (klineData.size() >= 2) {
        double sumSquaredReturns = 0.0;
        int count = 0;
        for (int j = qMax(0, klineData.size() - 20); j < klineData.size() - 1; ++j) {
            if (klineData[j].close > 0 && klineData[j + 1].close > 0) {
                double returnRate = (klineData[j + 1].close - klineData[j].close) / klineData[j].close;
                if (std::isfinite(returnRate)) {
                    sumSquaredReturns += returnRate * returnRate;
                    count++;
                }
            }
        }
        if (count > 0) {
            volatility = std::sqrt(sumSquaredReturns / count);
            // Validate volatility (typical range: 0.01 to 0.1 for daily volatility)
            if (!std::isfinite(volatility) || volatility < 0.0 || volatility > 1.0) {
                qWarning() << "generatePredictions: Invalid volatility:" << volatility;
                volatility = 0.02;  // Fallback to default
            }
        }
    }
    if (volatility <= 0 || !std::isfinite(volatility)) {
        volatility = 0.02;  // 默认2%的日波动率
    }
    
    // 基于平方根级别和趋势生成预测
    for (int i = 1; i <= days; ++i) {
        AnalysisPoint point;
        point.dateTime = lastKline.dateTime.addDays(i);
        
        // 基础预测：基于趋势，使用更大的系数让趋势更明显
        // trend是日变化率，直接乘以天数得到累计变化
        double trendEffect = trend * i;  // 趋势累积效应
        double basePrediction = currentPrice * (1.0 + trendEffect);
        
        // 考虑支撑/阻力位
        double nearestSupport = 0.0;
        double nearestResistance = 0.0;
        double supportStrength = 0.0;
        double resistanceStrength = 0.0;
        
        for (const SupportResistanceLevel& support : supports) {
            if (support.price < basePrediction && support.price > nearestSupport) {
                nearestSupport = support.price;
                supportStrength = support.strength;
            }
        }
        
        for (const SupportResistanceLevel& resistance : resistances) {
            if (resistance.price > basePrediction && 
                (nearestResistance == 0.0 || resistance.price < nearestResistance)) {
                nearestResistance = resistance.price;
                resistanceStrength = resistance.strength;
            }
        }
        
        // 调整预测价格：考虑支撑/阻力位的影响，但不强制设置为固定值
        double adjustedPrediction = basePrediction;
        double confidence = 0.5;
        
        // 如果接近支撑位，价格会被吸引向支撑位，但不完全等于支撑位
        if (nearestSupport > 0 && basePrediction < nearestSupport * 1.05) {
            double distanceToSupport = (basePrediction - nearestSupport) / nearestSupport;
            // 距离支撑位越近，吸引力越强
            double attractionFactor = (1.0 - distanceToSupport / 0.05) * supportStrength;
            attractionFactor = qBound(0.0, attractionFactor, 0.3);  // 最多调整30%
            adjustedPrediction = basePrediction * (1.0 - attractionFactor) + nearestSupport * attractionFactor;
            confidence = 0.5 + supportStrength * 0.3;
        }
        // 如果接近阻力位，价格会被吸引向阻力位
        else if (nearestResistance > 0 && basePrediction > nearestResistance * 0.95) {
            double distanceToResistance = (nearestResistance - basePrediction) / basePrediction;
            double attractionFactor = (1.0 - distanceToResistance / 0.05) * resistanceStrength;
            attractionFactor = qBound(0.0, attractionFactor, 0.3);
            adjustedPrediction = basePrediction * (1.0 - attractionFactor) + nearestResistance * attractionFactor;
            confidence = 0.5 + resistanceStrength * 0.3;
        }
        
        // 添加波动率影响，让远期预测有更大的不确定性
        // Formula: volatility_effect = volatility * price * sqrt(t) * factor
        // The sqrt(t) term accounts for time scaling of uncertainty (standard in finance)
        // Factor 0.5 is a conservative scaling factor
        double volatilityEffect = volatility * currentPrice * std::sqrt(static_cast<double>(i)) * 0.5;
        
        // Normalize by prediction period to keep adjustment proportional
        double volatilityAdjustment = volatilityEffect * (i / static_cast<double>(days));
        
        // Apply adjustment based on trend direction (deterministic, not random)
        adjustedPrediction += volatilityAdjustment * (trend > 0 ? 1.0 : (trend < 0 ? -1.0 : 0.0));
        
        // Validate adjusted prediction
        if (!std::isfinite(adjustedPrediction) || adjustedPrediction <= 0.0) {
            qWarning() << "generatePredictions: Invalid adjustedPrediction for day" << i << ":" << adjustedPrediction;
            adjustedPrediction = currentPrice;  // Fallback
        }
        
        // 确保预测价格合理 (至少为当前价格的1%，最多为当前价格的10倍)
        point.predictedPrice = qBound(currentPrice * 0.01, adjustedPrediction, currentPrice * 10.0);
        
        // 远期置信度递减: confidence(t) = confidence(0) * (1 - t * decay_rate)
        // decay_rate = 0.01 means 1% decrease per day
        double confidenceDecay = 1.0 - (i * 0.01);
        confidenceDecay = qBound(0.0, confidenceDecay, 1.0);
        point.confidence = qBound(0.0, confidence * confidenceDecay, 1.0);
        
        point.price = currentPrice;
        point.description = QString("预测价格: %1 (置信度: %2%)")
                          .arg(formatPrice(point.predictedPrice))
                          .arg(QString::number(point.confidence * 100, 'f', 1));
        
        predictions.append(point);
    }
    
    return predictions;
}

QString SquareRootAnalysis::generateSummary(const SquareRootAnalysisResult& result) const {
    QString summary;
    
    // HTML格式的样式
    summary += "<html><head><style>";
    summary += "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }";
    summary += "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }";
    summary += "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }";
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
    
    summary += "<h1>平方根分析结果</h1>";
    summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
               .arg(result.stockCode)
               .arg(result.analysisTime.toString("yyyy-MM-dd hh:mm:ss"));
    
    // 趋势分析
    summary += "<h2>趋势分析</h2>";
    QString trendColor = "neutral";
    QString trendText = "横盘整理";
    QString trendDesc = "股价在当前位置附近震荡，缺乏明确的方向性。";
    
    if (result.trendDirection > 0.5) {
        trendColor = "positive";
        trendText = "上涨趋势";
        trendDesc = "股价呈现明显的上涨趋势，短期内可能继续上涨。";
    } else if (result.trendDirection < -0.5) {
        trendColor = "negative";
        trendText = "下跌趋势";
        trendDesc = "股价呈现明显的下跌趋势，短期内可能继续下跌。";
    }
    
    summary += QString("<table><tr><th>指标</th><th>数值</th></tr>");
    summary += QString("<tr><td>趋势方向</td><td><span class='%1'>%2</span></td></tr>")
               .arg(trendColor).arg(trendText);
    summary += QString("<tr><td>趋势强度</td><td><span class='%1'>%2%%</span></td></tr>")
               .arg(trendColor)
               .arg(QString::number(std::abs(result.trendDirection) * 100, 'f', 2));
    summary += QString("<tr><td>整体置信度</td><td><span class='highlight'>%1%%</span></td></tr>")
               .arg(QString::number(result.confidence * 100, 'f', 1));
    summary += "</table>";
    summary += QString("<p class='info'>%1</p>").arg(trendDesc);
    
    // 支撑位分析 - 使用表格
    summary += "<h2>关键支撑位分析</h2>";
    if (!result.supportLevels.isEmpty()) {
        summary += "<table><tr><th>序号</th><th>价格</th><th>强度</th><th>说明</th></tr>";
        for (int i = 0; i < qMin(5, result.supportLevels.size()); ++i) {
            const SupportResistanceLevel& level = result.supportLevels[i];
            QString strengthClass = level.strength > 0.7 ? "positive" : (level.strength > 0.4 ? "neutral" : "info");
            QString strengthText = level.strength > 0.7 ? "强" : (level.strength > 0.4 ? "中" : "弱");
            QString desc = level.strength > 0.7 ? "强支撑位，股价下跌至此位置时可能获得较强支撑" :
                          (level.strength > 0.4 ? "中等支撑位，具有一定的支撑作用" : "弱支撑位，支撑作用有限");
            
            summary += QString("<tr><td>%1</td><td><span class='highlight'>%2</span></td><td><span class='%3'>%4 (%5%%)</span></td><td class='info'>%6</td></tr>")
                       .arg(i + 1)
                       .arg(formatPrice(level.price))
                       .arg(strengthClass)
                       .arg(strengthText)
                       .arg(QString::number(level.strength * 100, 'f', 1))
                       .arg(desc);
        }
        summary += "</table>";
    } else {
        summary += "<p class='info'>未发现明显的支撑位</p>";
    }
    
    // 阻力位分析 - 使用表格
    summary += "<h2>关键阻力位分析</h2>";
    if (!result.resistanceLevels.isEmpty()) {
        summary += "<table><tr><th>序号</th><th>价格</th><th>强度</th><th>说明</th></tr>";
        for (int i = 0; i < qMin(5, result.resistanceLevels.size()); ++i) {
            const SupportResistanceLevel& level = result.resistanceLevels[i];
            QString strengthClass = level.strength > 0.7 ? "positive" : (level.strength > 0.4 ? "neutral" : "info");
            QString strengthText = level.strength > 0.7 ? "强" : (level.strength > 0.4 ? "中" : "弱");
            QString desc = level.strength > 0.7 ? "强阻力位，股价上涨至此位置时可能遇到较强阻力" :
                          (level.strength > 0.4 ? "中等阻力位，具有一定的阻力作用" : "弱阻力位，阻力作用有限");
            
            summary += QString("<tr><td>%1</td><td><span class='highlight'>%2</span></td><td><span class='%3'>%4 (%5%%)</span></td><td class='info'>%6</td></tr>")
                       .arg(i + 1)
                       .arg(formatPrice(level.price))
                       .arg(strengthClass)
                       .arg(strengthText)
                       .arg(QString::number(level.strength * 100, 'f', 1))
                       .arg(desc);
        }
        summary += "</table>";
    } else {
        summary += "<p class='info'>未发现明显的阻力位</p>";
    }
    
    // 预测分析 - 使用表格
    if (!result.predictionPoints.isEmpty()) {
        summary += "<h2>未来价格预测</h2>";
        const AnalysisPoint& firstPrediction = result.predictionPoints.first();
        const AnalysisPoint& lastPrediction = result.predictionPoints.last();
        
        double priceChange = lastPrediction.predictedPrice - firstPrediction.price;
        double priceChangePercent = firstPrediction.price > 0 ? 
            (priceChange / firstPrediction.price) * 100.0 : 0.0;
        
        QString changeColor = priceChangePercent > 0 ? "positive" : (priceChangePercent < 0 ? "negative" : "neutral");
        QString changeSign = priceChangePercent > 0 ? "+" : "";
        
        summary += "<table><tr><th>指标</th><th>数值</th></tr>";
        summary += QString("<tr><td>当前价格</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(formatPrice(firstPrediction.price));
        summary += QString("<tr><td>%1天后预测价格</td><td><span class='highlight'>%2</span></td></tr>")
                   .arg(result.predictionPoints.size())
                   .arg(formatPrice(lastPrediction.predictedPrice));
        summary += QString("<tr><td>预期变化</td><td><span class='%1'>%2%3 (%4%5%%)</span></td></tr>")
                   .arg(changeColor)
                   .arg(changeSign)
                   .arg(formatPrice(priceChange))
                   .arg(changeSign)
                   .arg(QString::number(priceChangePercent, 'f', 2));
        summary += QString("<tr><td>预测置信度</td><td><span class='highlight'>%1%%</span></td></tr>")
                   .arg(QString::number(lastPrediction.confidence * 100, 'f', 1));
        summary += "</table>";
        
        // 详细预测表格（前10天）
        if (result.predictionPoints.size() > 1) {
            summary += "<h3>详细预测（前10天）</h3>";
            summary += "<table><tr><th>天数</th><th>预测价格</th><th>置信度</th></tr>";
            int showCount = qMin(10, result.predictionPoints.size());
            for (int i = 0; i < showCount; ++i) {
                const AnalysisPoint& point = result.predictionPoints[i];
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
        }
    }
    
    // 综合结论
    summary += "<h2>综合分析结论</h2>";
    
    QString qualityColor = result.confidence > 0.7 ? "positive" : (result.confidence > 0.4 ? "neutral" : "negative");
    QString qualityText = result.confidence > 0.7 ? "高" : (result.confidence > 0.4 ? "中等" : "低");
    QString qualityDesc = result.confidence > 0.7 ? "数据质量良好，分析结果较为可靠" :
                         (result.confidence > 0.4 ? "数据质量一般，分析结果仅供参考" : "数据质量较差，建议增加数据量或检查数据质量");
    
    summary += QString("<table><tr><th>指标</th><th>评价</th></tr>");
    summary += QString("<tr><td>分析质量</td><td><span class='%1'>%2</span></td></tr>")
               .arg(qualityColor).arg(qualityText);
    summary += QString("<tr><td colspan='2' class='info'>%1</td></tr>").arg(qualityDesc);
    summary += "</table>";
    
    // 投资建议
    summary += "<h2>投资建议</h2><ul>";
    if (result.trendDirection > 0.5 && !result.resistanceLevels.isEmpty()) {
        double nearestResistance = result.resistanceLevels.first().price;
        summary += "<li>当前处于<span class='positive'>上涨趋势</span>，可考虑持有或适当买入。</li>";
        summary += QString("<li>注意上方阻力位 <span class='highlight'>%1</span>，股价接近时需谨慎。</li>")
                   .arg(formatPrice(nearestResistance));
    } else if (result.trendDirection < -0.5 && !result.supportLevels.isEmpty()) {
        double nearestSupport = result.supportLevels.first().price;
        summary += "<li>当前处于<span class='negative'>下跌趋势</span>，建议谨慎操作或考虑减仓。</li>";
        summary += QString("<li>关注下方支撑位 <span class='highlight'>%1</span>，股价接近时可能反弹。</li>")
                   .arg(formatPrice(nearestSupport));
    } else {
        summary += "<li>当前趋势不明确，建议观望。</li>";
        summary += "<li>等待明确的突破信号后再做决策。</li>";
    }
    summary += "<li class='info'>以上分析仅供参考，投资有风险，决策需谨慎。</li></ul>";
    
    summary += "</body></html>";
    return summary;
}

SquareRootAnalysisResult SquareRootAnalysis::analyze(const StockData& stockData, int predictionDays) {
    SquareRootAnalysisResult result;
    
    // Input validation: predictionDays
    if (predictionDays <= 0 || predictionDays > 365) {
        result.summary = QString("错误: 预测天数无效 (%1)，应在1-365之间").arg(predictionDays);
        return result;
    }
    
    // Input validation: confidenceThreshold
    if (confidenceThreshold_ < 0.0 || confidenceThreshold_ > 1.0) {
        result.summary = QString("错误: 置信度阈值无效 (%1)，应在0.0-1.0之间").arg(confidenceThreshold_);
        return result;
    }
    
    // Input validation: squareRootStep
    if (squareRootStep_ <= 0.0) {
        result.summary = QString("错误: 平方根步长无效 (%1)，应大于0").arg(squareRootStep_);
        return result;
    }
    
    QVector<StockKLine> klineData = stockData.getKLineData();
    if (klineData.isEmpty()) {
        result.summary = "错误: 没有K线数据";
        return result;
    }
    
    // Input validation: minimum data requirement
    if (klineData.size() < 5) {
        result.summary = QString("错误: K线数据不足 (%1条)，至少需要5条数据").arg(klineData.size());
        return result;
    }
    
    StockInfo info = stockData.getStockInfo();
    result.stockCode = info.code.isEmpty() ? "UNKNOWN" : info.code;
    result.analysisTime = QDateTime::currentDateTime();
    
    // 计算价格范围
    double minPrice = std::numeric_limits<double>::max();
    double maxPrice = 0.0;
    int validPriceCount = 0;
    for (const StockKLine& kline : klineData) {
        // Validate individual K-line data
        if (kline.low > 0 && kline.high > 0 && kline.low <= kline.high && 
            kline.open > 0 && kline.close > 0) {
            minPrice = qMin(minPrice, kline.low);
            maxPrice = qMax(maxPrice, kline.high);
            validPriceCount++;
        }
    }
    
    if (validPriceCount < 5) {
        result.summary = QString("错误: 有效价格数据不足 (%1条)，至少需要5条有效数据").arg(validPriceCount);
        return result;
    }
    
    if (minPrice <= 0 || maxPrice <= 0 || minPrice >= maxPrice) {
        result.summary = QString("错误: 价格数据无效 (min=%1, max=%2)").arg(minPrice).arg(maxPrice);
        return result;
    }
    
    // 设置基础价格（使用最新收盘价）
    if (basePrice_ <= 0) {
        basePrice_ = klineData.last().close;
    }
    
    // 生成平方根级别
    QVector<double> levels = generateSquareRootLevels(minPrice * 0.8, maxPrice * 1.2);
    
    // 计算趋势
    result.trendDirection = calculateTrend(klineData);
    
    // 查找支撑位和阻力位
    result.supportLevels = findSupportLevels(levels, klineData);
    result.resistanceLevels = findResistanceLevels(levels, klineData);
    
    // 生成预测
    result.predictionPoints = generatePredictions(klineData, result.supportLevels, 
                                                  result.resistanceLevels, predictionDays);
    
    // 计算整体置信度
    double totalConfidence = 0.0;
    int count = 0;
    for (const AnalysisPoint& point : result.predictionPoints) {
        totalConfidence += point.confidence;
        count++;
    }
    for (const SupportResistanceLevel& level : result.supportLevels) {
        totalConfidence += level.strength;
        count++;
    }
    for (const SupportResistanceLevel& level : result.resistanceLevels) {
        totalConfidence += level.strength;
        count++;
    }
    
    result.confidence = count > 0 ? totalConfidence / count : 0.0;
    
    // 生成摘要
    result.summary = generateSummary(result);
    
    emit analysisCompleted(result);
    
    return result;
}

QJsonObject SquareRootAnalysisResult::toJson() const {
    QJsonObject obj;
    obj["stockCode"] = stockCode;
    obj["analysisTime"] = analysisTime.toString(Qt::ISODate);
    obj["trendDirection"] = trendDirection;
    obj["confidence"] = confidence;
    obj["summary"] = summary;
    
    QJsonArray predictionArray;
    for (const AnalysisPoint& point : predictionPoints) {
        QJsonObject pointObj;
        pointObj["dateTime"] = point.dateTime.toString(Qt::ISODate);
        pointObj["price"] = point.price;
        pointObj["predictedPrice"] = point.predictedPrice;
        pointObj["confidence"] = point.confidence;
        pointObj["description"] = point.description;
        predictionArray.append(pointObj);
    }
    obj["predictionPoints"] = predictionArray;
    
    QJsonArray supportArray;
    for (const SupportResistanceLevel& level : supportLevels) {
        QJsonObject levelObj;
        levelObj["price"] = level.price;
        levelObj["type"] = level.type;
        levelObj["strength"] = level.strength;
        levelObj["description"] = level.description;
        supportArray.append(levelObj);
    }
    obj["supportLevels"] = supportArray;
    
    QJsonArray resistanceArray;
    for (const SupportResistanceLevel& level : resistanceLevels) {
        QJsonObject levelObj;
        levelObj["price"] = level.price;
        levelObj["type"] = level.type;
        levelObj["strength"] = level.strength;
        levelObj["description"] = level.description;
        resistanceArray.append(levelObj);
    }
    obj["resistanceLevels"] = resistanceArray;
    
    return obj;
}

SquareRootAnalysisResult SquareRootAnalysisResult::fromJson(const QJsonObject& obj) {
    SquareRootAnalysisResult result;
    result.stockCode = obj["stockCode"].toString();
    result.analysisTime = QDateTime::fromString(obj["analysisTime"].toString(), Qt::ISODate);
    result.trendDirection = obj["trendDirection"].toDouble();
    result.confidence = obj["confidence"].toDouble();
    result.summary = obj["summary"].toString();
    
    QJsonArray predictionArray = obj["predictionPoints"].toArray();
    for (const QJsonValue& value : predictionArray) {
        QJsonObject pointObj = value.toObject();
        AnalysisPoint point;
        point.dateTime = QDateTime::fromString(pointObj["dateTime"].toString(), Qt::ISODate);
        point.price = pointObj["price"].toDouble();
        point.predictedPrice = pointObj["predictedPrice"].toDouble();
        point.confidence = pointObj["confidence"].toDouble();
        point.description = pointObj["description"].toString();
        result.predictionPoints.append(point);
    }
    
    QJsonArray supportArray = obj["supportLevels"].toArray();
    for (const QJsonValue& value : supportArray) {
        QJsonObject levelObj = value.toObject();
        SupportResistanceLevel level;
        level.price = levelObj["price"].toDouble();
        level.type = levelObj["type"].toString();
        level.strength = levelObj["strength"].toDouble();
        level.description = levelObj["description"].toString();
        result.supportLevels.append(level);
    }
    
    QJsonArray resistanceArray = obj["resistanceLevels"].toArray();
    for (const QJsonValue& value : resistanceArray) {
        QJsonObject levelObj = value.toObject();
        SupportResistanceLevel level;
        level.price = levelObj["price"].toDouble();
        level.type = levelObj["type"].toString();
        level.strength = levelObj["strength"].toDouble();
        level.description = levelObj["description"].toString();
        result.resistanceLevels.append(level);
    }
    
    return result;
}
