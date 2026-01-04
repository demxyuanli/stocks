#include "CandlestickPatternAnalysis.h"
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <numeric>

CandlestickPatternAnalysis::CandlestickPatternAnalysis(QObject *parent)
    : QObject(parent)
    , minPatternConfidence_(0.6)
    , lookbackPeriod_(30)
    , volumeConfirmation_(true)
{
}

CandlestickPatternAnalysis::~CandlestickPatternAnalysis() {
}

void CandlestickPatternAnalysis::setMinPatternConfidence(double confidence) {
    minPatternConfidence_ = qBound(0.0, confidence, 1.0);
}

void CandlestickPatternAnalysis::setLookbackPeriod(int days) {
    lookbackPeriod_ = qMax(5, days);
}

void CandlestickPatternAnalysis::setVolumeConfirmation(bool enabled) {
    volumeConfirmation_ = enabled;
}

double CandlestickPatternAnalysis::getMinPatternConfidence() const {
    return minPatternConfidence_;
}

int CandlestickPatternAnalysis::getLookbackPeriod() const {
    return lookbackPeriod_;
}

bool CandlestickPatternAnalysis::getVolumeConfirmation() const {
    return volumeConfirmation_;
}

double CandlestickPatternAnalysis::getBodySize(const StockKLine& kline) const {
    return std::abs(kline.close - kline.open);
}

double CandlestickPatternAnalysis::getUpperShadow(const StockKLine& kline) const {
    return kline.high - qMax(kline.open, kline.close);
}

double CandlestickPatternAnalysis::getLowerShadow(const StockKLine& kline) const {
    return qMin(kline.open, kline.close) - kline.low;
}

bool CandlestickPatternAnalysis::isBullishCandle(const StockKLine& kline) const {
    return kline.close > kline.open;
}

bool CandlestickPatternAnalysis::isBearishCandle(const StockKLine& kline) const {
    return kline.close < kline.open;
}

bool CandlestickPatternAnalysis::hasVolumeConfirmation(const QVector<StockKLine>& klineData, 
                                                       int index, bool bullish) const {
    if (!volumeConfirmation_ || index < 0 || index >= klineData.size()) {
        return true; // If volume confirmation disabled, always return true
    }
    
    // Calculate average volume for recent period
    int lookback = qMin(10, index);
    double avgVolume = 0.0;
    int count = 0;
    for (int i = qMax(0, index - lookback); i < index; ++i) {
        avgVolume += klineData[i].volume;
        count++;
    }
    if (count > 0) {
        avgVolume /= count;
    }
    
    // Check if current volume is above average (confirmation)
    if (avgVolume <= 0) return true;  // Avoid division by zero
    return klineData[index].volume > avgVolume * 0.8;
}

PatternMatch CandlestickPatternAnalysis::detectHammer(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 0 || index >= klineData.size()) return match;
    
    const StockKLine& kline = klineData[index];
    double body = getBodySize(kline);
    double upperShadow = getUpperShadow(kline);
    double lowerShadow = getLowerShadow(kline);
    double totalRange = kline.high - kline.low;
    
    if (totalRange == 0) return match;
    
    // Hammer: small body at top, long lower shadow (at least 2x body), small upper shadow
    bool isHammer = (lowerShadow >= 2.0 * body) && 
                    (upperShadow <= 0.1 * totalRange) &&
                    (body > 0);
    
    // Hammer should appear in downtrend for better reliability
    bool inDowntrend = isDowntrend(klineData, index, 5);
    if (isHammer && hasVolumeConfirmation(klineData, index, true)) {
        match.pattern = CandlestickPattern::HAMMER;
        match.startIndex = index;
        match.patternLength = 1;
        // Increase confidence if in downtrend (standard requirement)
        double baseConfidence = 0.5 + (lowerShadow / totalRange) * 0.4;
        match.confidence = inDowntrend ? qMin(0.9, baseConfidence + 0.1) : qMin(0.8, baseConfidence);
        match.description = inDowntrend ? 
            "锤头线：出现在下跌趋势中，可能预示底部反转" :
            "锤头线：形态符合，但未在明确下跌趋势中（可靠性降低）";
        match.prediction = "bullish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectShootingStar(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 0 || index >= klineData.size()) return match;
    
    const StockKLine& kline = klineData[index];
    double body = getBodySize(kline);
    double upperShadow = getUpperShadow(kline);
    double lowerShadow = getLowerShadow(kline);
    double totalRange = kline.high - kline.low;
    
    if (totalRange == 0) return match;
    
    // Shooting Star: small body at bottom, long upper shadow (at least 2x body), small lower shadow
    bool isShootingStar = (upperShadow >= 2.0 * body) && 
                          (lowerShadow <= 0.1 * totalRange) &&
                          (body > 0);
    
    // Shooting Star should appear in uptrend for better reliability
    bool inUptrend = isUptrend(klineData, index, 5);
    if (isShootingStar && hasVolumeConfirmation(klineData, index, false)) {
        match.pattern = CandlestickPattern::SHOOTING_STAR;
        match.startIndex = index;
        match.patternLength = 1;
        // Increase confidence if in uptrend (standard requirement)
        double baseConfidence = 0.5 + (upperShadow / totalRange) * 0.4;
        match.confidence = inUptrend ? qMin(0.9, baseConfidence + 0.1) : qMin(0.8, baseConfidence);
        match.description = inUptrend ?
            "射击之星：出现在上涨趋势中，可能预示顶部反转" :
            "射击之星：形态符合，但未在明确上涨趋势中（可靠性降低）";
        match.prediction = "bearish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectBullishEngulfing(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 1 || index >= klineData.size()) return match;
    
    const StockKLine& prev = klineData[index - 1];
    const StockKLine& curr = klineData[index];
    
    // Bullish Engulfing: previous bearish, current bullish, current engulfs previous
    bool isEngulfing = isBearishCandle(prev) && 
                       isBullishCandle(curr) &&
                       curr.open < prev.close &&
                       curr.close > prev.open;
    
    if (isEngulfing && hasVolumeConfirmation(klineData, index, true)) {
        match.pattern = CandlestickPattern::BULLISH_ENGULFING;
        match.startIndex = index - 1;
        match.patternLength = 2;
        double engulfRatio = getBodySize(curr) / getBodySize(prev);
        match.confidence = qMin(0.95, 0.6 + (engulfRatio - 1.0) * 0.2);
        match.description = "看涨吞没：当前阳线完全吞没前一根阴线，强烈看涨信号";
        match.prediction = "bullish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectBearishEngulfing(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 1 || index >= klineData.size()) return match;
    
    const StockKLine& prev = klineData[index - 1];
    const StockKLine& curr = klineData[index];
    
    // Bearish Engulfing: previous bullish, current bearish, current engulfs previous
    bool isEngulfing = isBullishCandle(prev) && 
                       isBearishCandle(curr) &&
                       curr.open > prev.close &&
                       curr.close < prev.open;
    
    if (isEngulfing && hasVolumeConfirmation(klineData, index, false)) {
        match.pattern = CandlestickPattern::BEARISH_ENGULFING;
        match.startIndex = index - 1;
        match.patternLength = 2;
        double engulfRatio = getBodySize(curr) / getBodySize(prev);
        match.confidence = qMin(0.95, 0.6 + (engulfRatio - 1.0) * 0.2);
        match.description = "看跌吞没：当前阴线完全吞没前一根阳线，强烈看跌信号";
        match.prediction = "bearish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectMorningStar(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 2 || index >= klineData.size()) return match;
    
    const StockKLine& first = klineData[index - 2];
    const StockKLine& second = klineData[index - 1];
    const StockKLine& third = klineData[index];
    
    // Morning Star: bearish, small body (gap), bullish
    bool isMorningStar = isBearishCandle(first) &&
                         getBodySize(second) < getBodySize(first) * 0.3 &&
                         isBullishCandle(third) &&
                         third.close > (first.open + first.close) / 2.0;
    
    if (isMorningStar && hasVolumeConfirmation(klineData, index, true)) {
        match.pattern = CandlestickPattern::MORNING_STAR;
        match.startIndex = index - 2;
        match.patternLength = 3;
        match.confidence = 0.75;
        match.description = "早晨之星：三根K线组合，预示下跌趋势可能结束";
        match.prediction = "bullish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectEveningStar(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 2 || index >= klineData.size()) return match;
    
    const StockKLine& first = klineData[index - 2];
    const StockKLine& second = klineData[index - 1];
    const StockKLine& third = klineData[index];
    
    // Evening Star: bullish, small body (gap), bearish
    bool isEveningStar = isBullishCandle(first) &&
                         getBodySize(second) < getBodySize(first) * 0.3 &&
                         isBearishCandle(third) &&
                         third.close < (first.open + first.close) / 2.0;
    
    if (isEveningStar && hasVolumeConfirmation(klineData, index, false)) {
        match.pattern = CandlestickPattern::EVENING_STAR;
        match.startIndex = index - 2;
        match.patternLength = 3;
        match.confidence = 0.75;
        match.description = "黄昏之星：三根K线组合，预示上涨趋势可能结束";
        match.prediction = "bearish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectDoji(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 0 || index >= klineData.size()) return match;
    
    const StockKLine& kline = klineData[index];
    double body = getBodySize(kline);
    double totalRange = kline.high - kline.low;
    
    if (totalRange == 0) return match;
    
    // Doji: very small body (less than 5% of range)
    bool isDoji = (body / totalRange) < 0.05;
    
    if (isDoji) {
        match.pattern = CandlestickPattern::DOJI;
        match.startIndex = index;
        match.patternLength = 1;
        match.confidence = 0.6;
        match.description = "十字星：多空力量平衡，可能预示趋势反转";
        match.prediction = "neutral";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectThreeWhiteSoldiers(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 2 || index >= klineData.size()) return match;
    
    const StockKLine& first = klineData[index - 2];
    const StockKLine& second = klineData[index - 1];
    const StockKLine& third = klineData[index];
    
    // Three White Soldiers: three consecutive bullish candles with increasing closes
    bool isThreeWhite = isBullishCandle(first) && 
                        isBullishCandle(second) &&
                        isBullishCandle(third) &&
                        second.close > first.close &&
                        third.close > second.close;
    
    if (isThreeWhite && hasVolumeConfirmation(klineData, index, true)) {
        match.pattern = CandlestickPattern::THREE_WHITE_SOLDIERS;
        match.startIndex = index - 2;
        match.patternLength = 3;
        match.confidence = 0.8;
        match.description = "三白兵：连续三根阳线，收盘价逐步上升，强烈看涨";
        match.prediction = "bullish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectThreeBlackCrows(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 2 || index >= klineData.size()) return match;
    
    const StockKLine& first = klineData[index - 2];
    const StockKLine& second = klineData[index - 1];
    const StockKLine& third = klineData[index];
    
    // Three Black Crows: three consecutive bearish candles with decreasing closes
    bool isThreeBlack = isBearishCandle(first) && 
                        isBearishCandle(second) &&
                        isBearishCandle(third) &&
                        second.close < first.close &&
                        third.close < second.close;
    
    if (isThreeBlack && hasVolumeConfirmation(klineData, index, false)) {
        match.pattern = CandlestickPattern::THREE_BLACK_CROWS;
        match.startIndex = index - 2;
        match.patternLength = 3;
        match.confidence = 0.8;
        match.description = "三只乌鸦：连续三根阴线，收盘价逐步下降，强烈看跌";
        match.prediction = "bearish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectPiercingLine(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 1 || index >= klineData.size()) return match;
    
    const StockKLine& prev = klineData[index - 1];
    const StockKLine& curr = klineData[index];
    
    // Piercing Line: bearish followed by bullish that opens below prev low but closes above midpoint
    bool isPiercing = isBearishCandle(prev) &&
                      isBullishCandle(curr) &&
                      curr.open < prev.low &&
                      curr.close > (prev.open + prev.close) / 2.0 &&
                      curr.close < prev.open;
    
    if (isPiercing && hasVolumeConfirmation(klineData, index, true)) {
        match.pattern = CandlestickPattern::PIERCING_LINE;
        match.startIndex = index - 1;
        match.patternLength = 2;
        match.confidence = 0.7;
        match.description = "刺透形态：看涨反转形态，出现在下跌趋势中";
        match.prediction = "bullish";
    }
    
    return match;
}

PatternMatch CandlestickPatternAnalysis::detectDarkCloudCover(const QVector<StockKLine>& klineData, int index) const {
    PatternMatch match;
    if (index < 1 || index >= klineData.size()) return match;
    
    const StockKLine& prev = klineData[index - 1];
    const StockKLine& curr = klineData[index];
    
    // Dark Cloud Cover: bullish followed by bearish that opens above prev high but closes below midpoint
    bool isDarkCloud = isBullishCandle(prev) &&
                       isBearishCandle(curr) &&
                       curr.open > prev.high &&
                       curr.close < (prev.open + prev.close) / 2.0 &&
                       curr.close > prev.close;
    
    if (isDarkCloud && hasVolumeConfirmation(klineData, index, false)) {
        match.pattern = CandlestickPattern::DARK_CLOUD_COVER;
        match.startIndex = index - 1;
        match.patternLength = 2;
        match.confidence = 0.7;
        match.description = "乌云盖顶：看跌反转形态，出现在上涨趋势中";
        match.prediction = "bearish";
    }
    
    return match;
}

QVector<PatternMatch> CandlestickPatternAnalysis::detectPatterns(const QVector<StockKLine>& klineData) const {
    QVector<PatternMatch> patterns;
    
    if (klineData.size() < 3) {
        return patterns;
    }
    
    int startIndex = qMax(0, (int)klineData.size() - lookbackPeriod_);
    
    for (int i = startIndex; i < klineData.size(); ++i) {
        // Try to detect each pattern type
        PatternMatch match;
        
        // Single candle patterns
        match = detectHammer(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue; // Avoid duplicate detection
        }
        
        match = detectShootingStar(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectDoji(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        // Two candle patterns
        match = detectBullishEngulfing(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectBearishEngulfing(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectPiercingLine(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectDarkCloudCover(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        // Three candle patterns
        match = detectMorningStar(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectEveningStar(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectThreeWhiteSoldiers(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
        
        match = detectThreeBlackCrows(klineData, i);
        if (match.pattern != CandlestickPattern::NONE && match.confidence >= minPatternConfidence_) {
            patterns.append(match);
            continue;
        }
    }
    
    return patterns;
}

double CandlestickPatternAnalysis::calculateSentiment(const QVector<PatternMatch>& patterns) const {
    if (patterns.isEmpty()) {
        return 0.0;
    }
    
    double weightedSum = 0.0;
    double totalWeight = 0.0;
    
    for (const PatternMatch& match : patterns) {
        double weight = match.confidence;
        if (match.prediction == "bullish") {
            weightedSum += weight * 1.0;
        } else if (match.prediction == "bearish") {
            weightedSum += weight * -1.0;
        }
        // neutral contributes 0
        totalWeight += weight;
    }
    
    return totalWeight > 0 ? (weightedSum / totalWeight) : 0.0;
}

QVector<PatternPredictionPoint> CandlestickPatternAnalysis::generatePredictions(
    const QVector<StockKLine>& klineData,
    const QVector<PatternMatch>& patterns,
    int predictionDays) const {
    
    QVector<PatternPredictionPoint> predictions;
    
    if (klineData.isEmpty() || patterns.isEmpty()) {
        return predictions;
    }
    
    const StockKLine& lastKline = klineData.last();
    double currentPrice = lastKline.close;
    
    // Use most recent patterns for prediction
    QVector<PatternMatch> recentPatterns;
    for (const PatternMatch& match : patterns) {
        if (match.startIndex >= klineData.size() - 10) {
            recentPatterns.append(match);
        }
    }
    
    if (recentPatterns.isEmpty()) {
        recentPatterns = patterns;
    }
    
    // Calculate overall sentiment
    double sentiment = calculateSentiment(recentPatterns);
    
    // Calculate average confidence
    double avgConfidence = 0.0;
    for (const PatternMatch& match : recentPatterns) {
        avgConfidence += match.confidence;
    }
    avgConfidence = recentPatterns.size() > 0 ? (avgConfidence / recentPatterns.size()) : 0.0;
    
    // Generate predictions for each day
    for (int day = 1; day <= predictionDays; ++day) {
        PatternPredictionPoint point;
        point.dateTime = lastKline.dateTime.addDays(day);
        point.currentPrice = currentPrice;
        
        // Predict price based on sentiment and pattern strength
        // Formula: price_change = sentiment * price * coefficient * day * confidence
        // sentiment ranges from -1.0 to 1.0, scale by confidence and time
        // Use smaller coefficient (0.005 instead of 0.01) for more conservative predictions
        // Validate inputs
        if (!std::isfinite(sentiment)) sentiment = 0.0;
        sentiment = qBound(-1.0, sentiment, 1.0);
        if (!std::isfinite(avgConfidence)) avgConfidence = 0.5;
        avgConfidence = qBound(0.0, avgConfidence, 1.0);
        
        double priceChange = sentiment * currentPrice * 0.005 * day * avgConfidence;
        
        // Validate price change (limit to reasonable range: -50% to +100%)
        priceChange = qBound(-currentPrice * 0.5, priceChange, currentPrice * 1.0);
        
        point.predictedPrice = currentPrice + priceChange;
        
        // Validate predicted price
        if (!std::isfinite(point.predictedPrice) || point.predictedPrice <= 0.0) {
            qWarning() << "generatePredictions: Invalid predictedPrice for day" << day;
            point.predictedPrice = currentPrice;  // Fallback
        }
        point.predictedPrice = qBound(currentPrice * 0.01, point.predictedPrice, currentPrice * 10.0);
        
        // 远期置信度递减: confidence(t) = confidence(0) * (1 - t * decay_rate)
        // decay_rate = 0.05 means 5% decrease per day
        double confidenceDecay = 1.0 - (day * 0.05);
        confidenceDecay = qBound(0.0, confidenceDecay, 1.0);
        point.confidence = qBound(0.0, avgConfidence * confidenceDecay, 1.0);
        
        // Use most recent pattern for description
        if (!recentPatterns.isEmpty()) {
            const PatternMatch& latestPattern = recentPatterns.last();
            point.patternName = getPatternName(latestPattern.pattern);
            point.predictionDirection = latestPattern.prediction;
            point.reasoning = latestPattern.description;
        } else {
            point.patternName = "无模式";
            point.predictionDirection = sentiment > 0.1 ? "bullish" : (sentiment < -0.1 ? "bearish" : "neutral");
            point.reasoning = QString("基于整体市场情绪：%1").arg(sentiment > 0 ? "看涨" : (sentiment < 0 ? "看跌" : "中性"));
        }
        
        predictions.append(point);
    }
    
    return predictions;
}

QString CandlestickPatternAnalysis::getPatternName(CandlestickPattern pattern) const {
    switch (pattern) {
        case CandlestickPattern::HAMMER: return "锤头线";
        case CandlestickPattern::SHOOTING_STAR: return "射击之星";
        case CandlestickPattern::BULLISH_ENGULFING: return "看涨吞没";
        case CandlestickPattern::BEARISH_ENGULFING: return "看跌吞没";
        case CandlestickPattern::MORNING_STAR: return "早晨之星";
        case CandlestickPattern::EVENING_STAR: return "黄昏之星";
        case CandlestickPattern::DOJI: return "十字星";
        case CandlestickPattern::THREE_WHITE_SOLDIERS: return "三白兵";
        case CandlestickPattern::THREE_BLACK_CROWS: return "三只乌鸦";
        case CandlestickPattern::PIERCING_LINE: return "刺透形态";
        case CandlestickPattern::DARK_CLOUD_COVER: return "乌云盖顶";
        default: return "未知模式";
    }
}

QString CandlestickPatternAnalysis::getPatternDescription(CandlestickPattern pattern) const {
    switch (pattern) {
        case CandlestickPattern::HAMMER: return "出现在下跌趋势底部，长下影线表示买盘力量，可能预示反转上涨";
        case CandlestickPattern::SHOOTING_STAR: return "出现在上涨趋势顶部，长上影线表示卖盘压力，可能预示反转下跌";
        case CandlestickPattern::BULLISH_ENGULFING: return "强烈的看涨反转信号，阳线完全吞没前一根阴线";
        case CandlestickPattern::BEARISH_ENGULFING: return "强烈的看跌反转信号，阴线完全吞没前一根阳线";
        case CandlestickPattern::MORNING_STAR: return "三根K线组合，预示下跌趋势可能结束，转向上涨";
        case CandlestickPattern::EVENING_STAR: return "三根K线组合，预示上涨趋势可能结束，转向下跌";
        case CandlestickPattern::DOJI: return "多空力量平衡，可能预示趋势反转或横盘";
        case CandlestickPattern::THREE_WHITE_SOLDIERS: return "连续三根阳线，收盘价逐步上升，强烈看涨信号";
        case CandlestickPattern::THREE_BLACK_CROWS: return "连续三根阴线，收盘价逐步下降，强烈看跌信号";
        case CandlestickPattern::PIERCING_LINE: return "看涨反转形态，出现在下跌趋势中";
        case CandlestickPattern::DARK_CLOUD_COVER: return "看跌反转形态，出现在上涨趋势中";
        default: return "未知模式";
    }
}

QString CandlestickPatternAnalysis::generateSummary(const CandlestickPatternAnalysisResult& result) const {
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
    
    summary += "<h1>K线模式分析结果</h1>";
    summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
               .arg(result.stockCode)
               .arg(result.analysisTime.toString("yyyy-MM-dd hh:mm:ss"));
    
    // 模式统计 - 使用表格
    summary += "<h2>模式统计</h2>";
    summary += "<table><tr><th>类型</th><th>数量</th></tr>";
    summary += QString("<tr><td>检测到模式总数</td><td><span class='highlight'>%1</span></td></tr>")
               .arg(result.totalPatterns);
    summary += QString("<tr><td>看涨模式</td><td><span class='positive'>%1</span></td></tr>")
               .arg(result.bullishPatterns);
    summary += QString("<tr><td>看跌模式</td><td><span class='negative'>%1</span></td></tr>")
               .arg(result.bearishPatterns);
    summary += QString("<tr><td>中性模式</td><td><span class='neutral'>%1</span></td></tr>")
               .arg(result.neutralPatterns);
    summary += "</table>";
    
    // 检测到的K线模式 - 使用表格
    if (!result.detectedPatterns.isEmpty()) {
        summary += "<h2>检测到的K线模式</h2>";
        summary += "<table><tr><th>序号</th><th>模式名称</th><th>置信度</th><th>说明</th></tr>";
        for (int i = 0; i < qMin(10, result.detectedPatterns.size()); ++i) {
            const PatternMatch& match = result.detectedPatterns[i];
            QString patternColor = match.pattern == CandlestickPattern::HAMMER || 
                                   match.pattern == CandlestickPattern::BULLISH_ENGULFING ||
                                   match.pattern == CandlestickPattern::MORNING_STAR ||
                                   match.pattern == CandlestickPattern::PIERCING_LINE ||
                                   match.pattern == CandlestickPattern::THREE_WHITE_SOLDIERS ? "positive" :
                                  (match.pattern == CandlestickPattern::BEARISH_ENGULFING ||
                                   match.pattern == CandlestickPattern::EVENING_STAR ||
                                   match.pattern == CandlestickPattern::DARK_CLOUD_COVER ||
                                   match.pattern == CandlestickPattern::THREE_BLACK_CROWS ||
                                   match.pattern == CandlestickPattern::SHOOTING_STAR ? "negative" : "neutral");
            
            summary += QString("<tr><td>%1</td><td><span class='%2'>%3</span></td><td>%4%%</td><td class='info'>%5</td></tr>")
                       .arg(i + 1)
                       .arg(patternColor)
                       .arg(getPatternName(match.pattern))
                       .arg(QString::number(match.confidence * 100, 'f', 1))
                       .arg(match.description);
        }
        if (result.detectedPatterns.size() > 10) {
            summary += QString("<tr><td colspan='4' class='info'>... 还有 %1 个模式</td></tr>")
                       .arg(result.detectedPatterns.size() - 10);
        }
        summary += "</table>";
    }
    
    // 整体市场情绪 - 使用表格
    summary += "<h2>整体市场情绪</h2>";
    QString sentimentColor = "neutral";
    QString sentimentText = "中性/横盘";
    if (result.overallSentiment > 0.3) {
        sentimentColor = "positive";
        sentimentText = "强烈看涨";
    } else if (result.overallSentiment > 0.1) {
        sentimentColor = "positive";
        sentimentText = "看涨";
    } else if (result.overallSentiment < -0.3) {
        sentimentColor = "negative";
        sentimentText = "强烈看跌";
    } else if (result.overallSentiment < -0.1) {
        sentimentColor = "negative";
        sentimentText = "看跌";
    }
    
    summary += "<table><tr><th>指标</th><th>数值</th></tr>";
    summary += QString("<tr><td>市场情绪</td><td><span class='%1'>%2</span></td></tr>")
               .arg(sentimentColor).arg(sentimentText);
    summary += QString("<tr><td>情绪指标</td><td><span class='highlight'>%1</span></td></tr>")
               .arg(QString::number(result.overallSentiment, 'f', 3));
    summary += QString("<tr><td>整体置信度</td><td><span class='highlight'>%1%%</span></td></tr>")
               .arg(QString::number(result.confidence * 100, 'f', 1));
    summary += "</table>";
    
    // 未来价格预测 - 使用表格
    if (!result.predictionPoints.isEmpty()) {
        summary += "<h2>未来价格预测</h2>";
        const PatternPredictionPoint& firstPred = result.predictionPoints.first();
        const PatternPredictionPoint& lastPred = result.predictionPoints.last();
        
        double priceChange = lastPred.predictedPrice - firstPred.currentPrice;
        double priceChangePercent = firstPred.currentPrice > 0 ? 
            (priceChange / firstPred.currentPrice) * 100.0 : 0.0;
        
        QString changeColor = priceChangePercent > 0 ? "positive" : (priceChangePercent < 0 ? "negative" : "neutral");
        QString changeSign = priceChangePercent > 0 ? "+" : "";
        QString directionText = firstPred.predictionDirection == "bullish" ? "看涨" : 
                               (firstPred.predictionDirection == "bearish" ? "看跌" : "中性");
        QString directionColor = firstPred.predictionDirection == "bullish" ? "positive" :
                                (firstPred.predictionDirection == "bearish" ? "negative" : "neutral");
        
        summary += "<table><tr><th>指标</th><th>数值</th></tr>";
        summary += QString("<tr><td>当前价格</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(QString::number(firstPred.currentPrice, 'f', 2));
        summary += QString("<tr><td>预测价格 (第1天)</td><td><span class='highlight'>%1</span> (置信度: %2%%)</td></tr>")
                   .arg(QString::number(firstPred.predictedPrice, 'f', 2))
                   .arg(QString::number(firstPred.confidence * 100, 'f', 1));
        summary += QString("<tr><td>预测价格 (第%1天)</td><td><span class='highlight'>%2</span> (置信度: %3%%)</td></tr>")
                   .arg(result.predictionPoints.size())
                   .arg(QString::number(lastPred.predictedPrice, 'f', 2))
                   .arg(QString::number(lastPred.confidence * 100, 'f', 1));
        summary += QString("<tr><td>预期价格变化</td><td><span class='%1'>%2%3 (%4%5%%)</span></td></tr>")
                   .arg(changeColor)
                   .arg(changeSign)
                   .arg(QString::number(priceChange, 'f', 2))
                   .arg(changeSign)
                   .arg(QString::number(priceChangePercent, 'f', 2));
        summary += "</table>";
        
        summary += "<h3>预测依据</h3>";
        summary += "<table><tr><th>项目</th><th>内容</th></tr>";
        summary += QString("<tr><td>主要模式</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(firstPred.patternName);
        summary += QString("<tr><td>预测方向</td><td><span class='%1'>%2</span></td></tr>")
                   .arg(directionColor).arg(directionText);
        summary += QString("<tr><td colspan='2' class='info'>分析理由: %1</td></tr>")
                   .arg(firstPred.reasoning);
        summary += "</table>";
    }
    
    // 综合分析结论
    summary += "<h2>综合分析结论</h2>";
    QString conclusionColor = "neutral";
    QString conclusionText = "本次K线模式分析结果置信度较低或未检测到明显模式，建议谨慎参考，并结合其他分析方法。";
    
    if (result.confidence > 0.7 && result.totalPatterns >= 3) {
        conclusionColor = "positive";
        conclusionText = "本次K线模式分析结果具有较高的置信度，检测到多个有效模式，对未来走势判断具有较强参考价值。";
    } else if (result.confidence > 0.5 && result.totalPatterns >= 1) {
        conclusionColor = "neutral";
        conclusionText = "本次K线模式分析结果具有中等置信度，检测到部分有效模式，可作为参考，但需结合其他信息进行判断。";
    }
    
    summary += QString("<p class='%1'>%2</p>").arg(conclusionColor).arg(conclusionText);
    
    // 投资建议
    summary += "<h2>投资建议</h2><ul>";
    if (result.overallSentiment > 0.3 && result.confidence > 0.6) {
        summary += "<li>鉴于<span class='positive'>强烈的看涨信号</span>和较高的置信度，建议关注买入机会，但需注意风险控制和止损。</li>";
    } else if (result.overallSentiment < -0.3 && result.confidence > 0.6) {
        summary += "<li>鉴于<span class='negative'>强烈的看跌信号</span>和较高的置信度，建议规避风险，考虑卖出或观望。</li>";
    } else if (result.overallSentiment > 0.1 && result.confidence > 0.5) {
        summary += "<li>市场情绪偏向<span class='positive'>看涨</span>，可适度关注，但需密切关注市场变化和支撑位表现。</li>";
    } else if (result.overallSentiment < -0.1 && result.confidence > 0.5) {
        summary += "<li>市场情绪偏向<span class='negative'>看跌</span>，建议谨慎操作，等待市场企稳。</li>";
    } else {
        summary += "<li>市场方向不明，建议观望，等待趋势明朗或结合其他分析方法。</li>";
    }
    summary += "<li class='info'>K线模式分析基于历史价格形态，市场存在不确定性，投资有风险，决策需谨慎。单一模式预测准确率约50-60%，建议结合多种分析方法。</li></ul>";
    
    summary += "</body></html>";
    return summary;
}

CandlestickPatternAnalysisResult CandlestickPatternAnalysis::analyze(const StockData& stockData, int predictionDays) {
    CandlestickPatternAnalysisResult result;
    
    // Input validation: predictionDays
    if (predictionDays <= 0 || predictionDays > 365) {
        result.summary = QString("错误: 预测天数无效 (%1)，应在1-365之间").arg(predictionDays);
        return result;
    }
    
    // Input validation: analysis parameters
    if (minPatternConfidence_ < 0.0 || minPatternConfidence_ > 1.0) {
        result.summary = QString("错误: 最小模式置信度无效 (%1)，应在0.0-1.0之间").arg(minPatternConfidence_);
        return result;
    }
    if (lookbackPeriod_ < 5 || lookbackPeriod_ > 365) {
        result.summary = QString("错误: 回看周期无效 (%1)，应在5-365之间").arg(lookbackPeriod_);
        return result;
    }
    
    QVector<StockKLine> klineData = stockData.getKLineData();
    if (klineData.isEmpty()) {
        result.summary = "错误: 没有可用的K线数据";
        return result;
    }
    
    // Input validation: minimum data requirement
    if (klineData.size() < 3) {
        result.summary = QString("错误: K线数据不足 (%1条)，至少需要3条数据").arg(klineData.size());
        return result;
    }
    
    StockInfo info = stockData.getStockInfo();
    result.stockCode = info.code.isEmpty() ? "UNKNOWN" : info.code;
    result.analysisTime = QDateTime::currentDateTime();
    
    // Detect patterns
    result.detectedPatterns = detectPatterns(klineData);
    result.totalPatterns = result.detectedPatterns.size();
    
    // Count pattern types
    for (const PatternMatch& match : result.detectedPatterns) {
        if (match.prediction == "bullish") {
            result.bullishPatterns++;
        } else if (match.prediction == "bearish") {
            result.bearishPatterns++;
        } else {
            result.neutralPatterns++;
        }
    }
    
    // Calculate overall sentiment
    result.overallSentiment = calculateSentiment(result.detectedPatterns);
    
    // Generate predictions
    result.predictionPoints = generatePredictions(klineData, result.detectedPatterns, predictionDays);
    
    // Calculate overall confidence
    if (!result.detectedPatterns.isEmpty()) {
        double totalConfidence = 0.0;
        for (const PatternMatch& match : result.detectedPatterns) {
            totalConfidence += match.confidence;
        }
        result.confidence = totalConfidence / result.detectedPatterns.size();
    } else {
        result.confidence = 0.3; // Low confidence if no patterns detected
    }
    
    // Generate summary
    result.summary = generateSummary(result);
    
    emit analysisCompleted(result);
    
    return result;
}

QJsonObject CandlestickPatternAnalysisResult::toJson() const {
    QJsonObject obj;
    obj["stockCode"] = stockCode;
    obj["analysisTime"] = analysisTime.toString(Qt::ISODate);
    obj["totalPatterns"] = totalPatterns;
    obj["bullishPatterns"] = bullishPatterns;
    obj["bearishPatterns"] = bearishPatterns;
    obj["neutralPatterns"] = neutralPatterns;
    obj["overallSentiment"] = overallSentiment;
    obj["confidence"] = confidence;
    obj["summary"] = summary;
    
    QJsonArray patternsArray;
    for (const PatternMatch& match : detectedPatterns) {
        QJsonObject patternObj;
        patternObj["pattern"] = static_cast<int>(match.pattern);
        patternObj["startIndex"] = match.startIndex;
        patternObj["patternLength"] = match.patternLength;
        patternObj["confidence"] = match.confidence;
        patternObj["description"] = match.description;
        patternObj["prediction"] = match.prediction;
        patternsArray.append(patternObj);
    }
    obj["detectedPatterns"] = patternsArray;
    
    QJsonArray predictionsArray;
    for (const PatternPredictionPoint& point : predictionPoints) {
        QJsonObject predObj;
        predObj["dateTime"] = point.dateTime.toString(Qt::ISODate);
        predObj["currentPrice"] = point.currentPrice;
        predObj["predictedPrice"] = point.predictedPrice;
        predObj["confidence"] = point.confidence;
        predObj["patternName"] = point.patternName;
        predObj["predictionDirection"] = point.predictionDirection;
        predObj["reasoning"] = point.reasoning;
        predictionsArray.append(predObj);
    }
    obj["predictionPoints"] = predictionsArray;
    
    return obj;
}

CandlestickPatternAnalysisResult CandlestickPatternAnalysisResult::fromJson(const QJsonObject& obj) {
    CandlestickPatternAnalysisResult result;
    result.stockCode = obj["stockCode"].toString();
    result.analysisTime = QDateTime::fromString(obj["analysisTime"].toString(), Qt::ISODate);
    result.totalPatterns = obj["totalPatterns"].toInt();
    result.bullishPatterns = obj["bullishPatterns"].toInt();
    result.bearishPatterns = obj["bearishPatterns"].toInt();
    result.neutralPatterns = obj["neutralPatterns"].toInt();
    result.overallSentiment = obj["overallSentiment"].toDouble();
    result.confidence = obj["confidence"].toDouble();
    result.summary = obj["summary"].toString();
    
    QJsonArray patternsArray = obj["detectedPatterns"].toArray();
    for (const QJsonValue& value : patternsArray) {
        QJsonObject patternObj = value.toObject();
        PatternMatch match;
        match.pattern = static_cast<CandlestickPattern>(patternObj["pattern"].toInt());
        match.startIndex = patternObj["startIndex"].toInt();
        match.patternLength = patternObj["patternLength"].toInt();
        match.confidence = patternObj["confidence"].toDouble();
        match.description = patternObj["description"].toString();
        match.prediction = patternObj["prediction"].toString();
        result.detectedPatterns.append(match);
    }
    
    QJsonArray predictionsArray = obj["predictionPoints"].toArray();
    for (const QJsonValue& value : predictionsArray) {
        QJsonObject predObj = value.toObject();
        PatternPredictionPoint point;
        point.dateTime = QDateTime::fromString(predObj["dateTime"].toString(), Qt::ISODate);
        point.currentPrice = predObj["currentPrice"].toDouble();
        point.predictedPrice = predObj["predictedPrice"].toDouble();
        point.confidence = predObj["confidence"].toDouble();
        point.patternName = predObj["patternName"].toString();
        point.predictionDirection = predObj["predictionDirection"].toString();
        point.reasoning = predObj["reasoning"].toString();
        result.predictionPoints.append(point);
    }
    
    return result;
}

bool CandlestickPatternAnalysis::isDowntrend(const QVector<StockKLine>& klineData, int index, int lookback) const {
    if (index < lookback || index >= klineData.size()) return false;
    
    // Calculate average price change over lookback period
    double sumChange = 0.0;
    int count = 0;
    for (int i = qMax(0, index - lookback + 1); i < index; ++i) {
        if (i + 1 < klineData.size() && klineData[i].close > 0) {
            double change = (klineData[i + 1].close - klineData[i].close) / klineData[i].close;
            sumChange += change;
            count++;
        }
    }
    
    if (count == 0) return false;
    double avgChange = sumChange / count;
    
    // Downtrend: average change is negative
    return avgChange < -0.001;  // At least 0.1% average decline
}

bool CandlestickPatternAnalysis::isUptrend(const QVector<StockKLine>& klineData, int index, int lookback) const {
    if (index < lookback || index >= klineData.size()) return false;
    
    // Calculate average price change over lookback period
    double sumChange = 0.0;
    int count = 0;
    for (int i = qMax(0, index - lookback + 1); i < index; ++i) {
        if (i + 1 < klineData.size() && klineData[i].close > 0) {
            double change = (klineData[i + 1].close - klineData[i].close) / klineData[i].close;
            sumChange += change;
            count++;
        }
    }
    
    if (count == 0) return false;
    double avgChange = sumChange / count;
    
    // Uptrend: average change is positive
    return avgChange > 0.001;  // At least 0.1% average increase
}

