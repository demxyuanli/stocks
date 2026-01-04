#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include "StockData.h"

// Technical indicator result
struct IndicatorResult {
    QDateTime date;
    double value;
    QString signal;  // "buy", "sell", "hold", "oversold", "overbought"
    
    IndicatorResult() : value(0.0) {}
};

// Technical indicators calculator
class TechnicalIndicators : public QObject {
    Q_OBJECT

public:
    explicit TechnicalIndicators(QObject *parent = nullptr);
    ~TechnicalIndicators();

    /**
     * @brief Calculate Simple Moving Average (SMA)
     * @param klineData K-line data
     * @param period Period (e.g., 5, 10, 20, 50, 200)
     * @return Vector of SMA values with dates
     */
    QVector<IndicatorResult> calculateSMA(const QVector<StockKLine>& klineData, int period) const;

    /**
     * @brief Calculate Exponential Moving Average (EMA)
     * @param klineData K-line data
     * @param period Period (e.g., 12, 26)
     * @return Vector of EMA values with dates
     */
    QVector<IndicatorResult> calculateEMA(const QVector<StockKLine>& klineData, int period) const;

    /**
     * @brief Calculate Relative Strength Index (RSI)
     * @param klineData K-line data
     * @param period Period (default: 14)
     * @return Vector of RSI values (0-100) with signals
     */
    QVector<IndicatorResult> calculateRSI(const QVector<StockKLine>& klineData, int period = 14) const;

    /**
     * @brief Calculate MACD (Moving Average Convergence Divergence)
     * @param klineData K-line data
     * @param fastPeriod Fast EMA period (default: 12)
     * @param slowPeriod Slow EMA period (default: 26)
     * @param signalPeriod Signal line period (default: 9)
     * @return MACD line, signal line, and histogram
     */
    struct MACDResult {
        QVector<IndicatorResult> macdLine;
        QVector<IndicatorResult> signalLine;
        QVector<IndicatorResult> histogram;
    };
    MACDResult calculateMACD(const QVector<StockKLine>& klineData, 
                            int fastPeriod = 12, int slowPeriod = 26, int signalPeriod = 9) const;

    /**
     * @brief Calculate Bollinger Bands
     * @param klineData K-line data
     * @param period Period (default: 20)
     * @param stdDev Standard deviation multiplier (default: 2.0)
     * @return Upper band, middle band (SMA), lower band
     */
    struct BollingerBandsResult {
        QVector<IndicatorResult> upperBand;
        QVector<IndicatorResult> middleBand;  // SMA
        QVector<IndicatorResult> lowerBand;
    };
    BollingerBandsResult calculateBollingerBands(const QVector<StockKLine>& klineData, 
                                                 int period = 20, double stdDev = 2.0) const;

    /**
     * @brief Calculate Volume Weighted Average Price (VWAP)
     * @param klineData K-line data
     * @return Vector of VWAP values
     */
    QVector<IndicatorResult> calculateVWAP(const QVector<StockKLine>& klineData) const;

    /**
     * @brief Calculate momentum (rate of change)
     * @param klineData K-line data
     * @param period Period (default: 10)
     * @return Vector of momentum values
     */
    QVector<IndicatorResult> calculateMomentum(const QVector<StockKLine>& klineData, int period = 10) const;

signals:
    void calculationProgress(int current, int total);
};

