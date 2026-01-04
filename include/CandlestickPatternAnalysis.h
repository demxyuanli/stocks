#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include "StockData.h"

// K线模式类型
enum class CandlestickPattern {
    NONE,
    // Bullish patterns
    HAMMER,              // 锤头线
    BULLISH_ENGULFING,   // 看涨吞没
    MORNING_STAR,        // 早晨之星
    PIERCING_LINE,       // 刺透形态
    THREE_WHITE_SOLDIERS, // 三白兵
    // Bearish patterns
    SHOOTING_STAR,       // 射击之星
    BEARISH_ENGULFING,   // 看跌吞没
    EVENING_STAR,        // 黄昏之星
    DARK_CLOUD_COVER,    // 乌云盖顶
    THREE_BLACK_CROWS,   // 三只乌鸦
    // Neutral patterns
    DOJI,                // 十字星
    SPINNING_TOP,        // 纺锤线
    HANGING_MAN,         // 上吊线
    INVERTED_HAMMER      // 倒锤头
};

// 模式识别结果
struct PatternMatch {
    CandlestickPattern pattern;
    int startIndex;      // 模式开始的K线索引
    int patternLength;   // 模式包含的K线数量
    double confidence;   // 模式识别置信度 0.0-1.0
    QString description; // 模式描述
    QString prediction;  // 预测方向: "bullish", "bearish", "neutral"
    
    PatternMatch() : pattern(CandlestickPattern::NONE), startIndex(-1), 
                     patternLength(0), confidence(0.0) {}
};

// 预测点
struct PatternPredictionPoint {
    QDateTime dateTime;
    double currentPrice;
    double predictedPrice;
    double confidence;
    QString patternName;
    QString predictionDirection;
    QString reasoning;
    
    PatternPredictionPoint() : currentPrice(0.0), predictedPrice(0.0), confidence(0.0) {}
};

// K线模式分析结果
struct CandlestickPatternAnalysisResult {
    QString stockCode;
    QDateTime analysisTime;
    QVector<PatternMatch> detectedPatterns;
    QVector<PatternPredictionPoint> predictionPoints;
    int totalPatterns;
    int bullishPatterns;
    int bearishPatterns;
    int neutralPatterns;
    double overallSentiment;  // -1.0 (bearish) to 1.0 (bullish)
    double confidence;
    QString summary;
    
    CandlestickPatternAnalysisResult() 
        : totalPatterns(0), bullishPatterns(0), bearishPatterns(0), 
          neutralPatterns(0), overallSentiment(0.0), confidence(0.0) {}
    
    QJsonObject toJson() const;
    static CandlestickPatternAnalysisResult fromJson(const QJsonObject& obj);
};

class CandlestickPatternAnalysis : public QObject {
    Q_OBJECT

public:
    explicit CandlestickPatternAnalysis(QObject *parent = nullptr);
    ~CandlestickPatternAnalysis();

    // Execute pattern analysis
    CandlestickPatternAnalysisResult analyze(const StockData& stockData, int predictionDays = 10);

    // Set parameters
    void setMinPatternConfidence(double confidence);
    void setLookbackPeriod(int days);
    void setVolumeConfirmation(bool enabled);

    // Get parameters
    double getMinPatternConfidence() const;
    int getLookbackPeriod() const;
    bool getVolumeConfirmation() const;

signals:
    void analysisCompleted(const CandlestickPatternAnalysisResult& result);
    void analysisProgress(int current, int total);

private:
    double minPatternConfidence_;
    int lookbackPeriod_;
    bool volumeConfirmation_;

    // Pattern detection methods
    QVector<PatternMatch> detectPatterns(const QVector<StockKLine>& klineData) const;
    
    // Individual pattern detection
    PatternMatch detectHammer(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectShootingStar(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectBullishEngulfing(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectBearishEngulfing(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectMorningStar(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectEveningStar(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectDoji(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectThreeWhiteSoldiers(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectThreeBlackCrows(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectPiercingLine(const QVector<StockKLine>& klineData, int index) const;
    PatternMatch detectDarkCloudCover(const QVector<StockKLine>& klineData, int index) const;
    
    // Helper methods for pattern detection
    double getBodySize(const StockKLine& kline) const;
    double getUpperShadow(const StockKLine& kline) const;
    double getLowerShadow(const StockKLine& kline) const;
    bool isBullishCandle(const StockKLine& kline) const;
    bool isBearishCandle(const StockKLine& kline) const;
    bool hasVolumeConfirmation(const QVector<StockKLine>& klineData, int index, bool bullish) const;
    
    // Trend context checking (improves pattern reliability)
    bool isDowntrend(const QVector<StockKLine>& klineData, int index, int lookback = 5) const;
    bool isUptrend(const QVector<StockKLine>& klineData, int index, int lookback = 5) const;
    
    // Prediction generation
    QVector<PatternPredictionPoint> generatePredictions(
        const QVector<StockKLine>& klineData,
        const QVector<PatternMatch>& patterns,
        int predictionDays) const;
    
    // Calculate overall sentiment
    double calculateSentiment(const QVector<PatternMatch>& patterns) const;
    
    // Generate summary
    QString generateSummary(const CandlestickPatternAnalysisResult& result) const;
    QString getPatternName(CandlestickPattern pattern) const;
    QString getPatternDescription(CandlestickPattern pattern) const;
};

