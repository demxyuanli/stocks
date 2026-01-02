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
    
    double avgChange = sumChange / count;
    return avgChange > 0.01 ? 1.0 : (avgChange < -0.01 ? -1.0 : 0.0);
}

double SquareRootAnalysis::calculateSupportStrength(double price, const QVector<StockKLine>& klineData) const {
    if (klineData.isEmpty()) return 0.0;
    
    double tolerance = price * 0.02;  // 2%容差
    int touchCount = 0;
    double totalStrength = 0.0;
    
    for (const StockKLine& kline : klineData) {
        if (std::abs(kline.low - price) <= tolerance) {
            touchCount++;
            // 计算强度：接近程度和成交量
            double distance = std::abs(kline.low - price) / tolerance;
            double strength = (1.0 - distance) * (1.0 + std::log10(kline.volume + 1) / 10.0);
            totalStrength += qBound(0.0, strength, 1.0);
        }
    }
    
    if (touchCount == 0) return 0.0;
    
    return qBound(0.0, totalStrength / touchCount, 1.0);
}

double SquareRootAnalysis::calculateResistanceStrength(double price, const QVector<StockKLine>& klineData) const {
    if (klineData.isEmpty()) return 0.0;
    
    double tolerance = price * 0.02;  // 2%容差
    int touchCount = 0;
    double totalStrength = 0.0;
    
    for (const StockKLine& kline : klineData) {
        if (std::abs(kline.high - price) <= tolerance) {
            touchCount++;
            // 计算强度：接近程度和成交量
            double distance = std::abs(kline.high - price) / tolerance;
            double strength = (1.0 - distance) * (1.0 + std::log10(kline.volume + 1) / 10.0);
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
    
    if (klineData.isEmpty()) {
        return predictions;
    }
    
    const StockKLine& lastKline = klineData.last();
    double currentPrice = lastKline.close;
    double trend = calculateTrend(klineData);
    
    // 基于平方根级别和趋势生成预测
    for (int i = 1; i <= days; ++i) {
        AnalysisPoint point;
        point.dateTime = lastKline.dateTime.addDays(i);
        
        // 基础预测：基于趋势
        double basePrediction = currentPrice * (1.0 + trend * 0.001 * i);
        
        // 考虑支撑/阻力位
        double nearestSupport = 0.0;
        double nearestResistance = 0.0;
        
        for (const SupportResistanceLevel& support : supports) {
            if (support.price < basePrediction && support.price > nearestSupport) {
                nearestSupport = support.price;
            }
        }
        
        for (const SupportResistanceLevel& resistance : resistances) {
            if (resistance.price > basePrediction && 
                (nearestResistance == 0.0 || resistance.price < nearestResistance)) {
                nearestResistance = resistance.price;
            }
        }
        
        // 调整预测价格
        if (nearestSupport > 0 && basePrediction < nearestSupport * 1.02) {
            point.predictedPrice = nearestSupport * 1.01;  // 略高于支撑位
            point.confidence = 0.7;
        } else if (nearestResistance > 0 && basePrediction > nearestResistance * 0.98) {
            point.predictedPrice = nearestResistance * 0.99;  // 略低于阻力位
            point.confidence = 0.7;
        } else {
            point.predictedPrice = basePrediction;
            point.confidence = 0.5;
        }
        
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
    
    summary += QString("股票代码: %1\n").arg(result.stockCode);
    summary += QString("分析时间: %1\n\n").arg(result.analysisTime.toString("yyyy-MM-dd hh:mm:ss"));
    
    // 趋势
    if (result.trendDirection > 0.5) {
        summary += "趋势: 上涨\n";
    } else if (result.trendDirection < -0.5) {
        summary += "趋势: 下跌\n";
    } else {
        summary += "趋势: 横盘\n";
    }
    
    summary += QString("整体置信度: %1%\n\n").arg(QString::number(result.confidence * 100, 'f', 1));
    
    // 支撑位
    if (!result.supportLevels.isEmpty()) {
        summary += "关键支撑位:\n";
        for (int i = 0; i < qMin(3, result.supportLevels.size()); ++i) {
            summary += QString("  %1\n").arg(result.supportLevels[i].description);
        }
        summary += "\n";
    }
    
    // 阻力位
    if (!result.resistanceLevels.isEmpty()) {
        summary += "关键阻力位:\n";
        for (int i = 0; i < qMin(3, result.resistanceLevels.size()); ++i) {
            summary += QString("  %1\n").arg(result.resistanceLevels[i].description);
        }
        summary += "\n";
    }
    
    // 预测
    if (!result.predictionPoints.isEmpty()) {
        summary += "未来预测:\n";
        const AnalysisPoint& lastPrediction = result.predictionPoints.last();
        summary += QString("  %1天后预测价格: %2\n")
                  .arg(result.predictionPoints.size())
                  .arg(formatPrice(lastPrediction.predictedPrice));
    }
    
    return summary;
}

SquareRootAnalysisResult SquareRootAnalysis::analyze(const StockData& stockData, int predictionDays) {
    SquareRootAnalysisResult result;
    
    QVector<StockKLine> klineData = stockData.getKLineData();
    if (klineData.isEmpty()) {
        result.summary = "错误: 没有K线数据";
        return result;
    }
    
    StockInfo info = stockData.getStockInfo();
    result.stockCode = info.code.isEmpty() ? "UNKNOWN" : info.code;
    result.analysisTime = QDateTime::currentDateTime();
    
    // 计算价格范围
    double minPrice = std::numeric_limits<double>::max();
    double maxPrice = 0.0;
    for (const StockKLine& kline : klineData) {
        minPrice = qMin(minPrice, kline.low);
        maxPrice = qMax(maxPrice, kline.high);
    }
    
    if (minPrice <= 0 || maxPrice <= 0) {
        result.summary = "错误: 价格数据无效";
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
