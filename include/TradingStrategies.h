#pragma once

#include <QObject>
#include <QVector>
#include <QDateTime>
#include <QMap>
#include "StockData.h"

// Trading signal
struct TradingSignal {
    QDateTime date;
    QString action;      // "buy", "sell", "hold"
    double price;        // Signal price
    double confidence;   // 0.0-1.0
    QString reason;      // Reason for signal
    
    TradingSignal() : price(0.0), confidence(0.0) {}
};

// Forward declaration
class TechnicalIndicators;

// Trading strategy result
struct StrategyResult {
    QString strategyName;
    QVector<TradingSignal> tradingSignals;  // Renamed from 'signals' to avoid Qt keyword conflict
    double totalReturn;      // Total return percentage
    int totalTrades;         // Number of trades
    int winningTrades;       // Number of winning trades
    double winRate;          // Win rate (0.0-1.0)
    double sharpeRatio;     // Sharpe ratio
    QString summary;
    
    StrategyResult() 
        : totalReturn(0.0), totalTrades(0), winningTrades(0)
        , winRate(0.0), sharpeRatio(0.0) {}
};

/**
 * @brief Trading Strategies Implementation
 * 
 * Implements various trading strategies based on OHLCV data:
 * - Trend Following
 * - Mean Reversion
 * - Momentum Trading
 */
class TradingStrategies : public QObject {
    Q_OBJECT

public:
    explicit TradingStrategies(QObject *parent = nullptr);
    ~TradingStrategies();

    /**
     * @brief Trend Following Strategy
     * Uses moving average crossovers or price breakouts
     * @param klineData K-line data
     * @param fastPeriod Fast MA period (default: 50)
     * @param slowPeriod Slow MA period (default: 200)
     * @return Strategy result with signals
     */
    StrategyResult trendFollowing(const QVector<StockKLine>& klineData, 
                                  int fastPeriod = 50, int slowPeriod = 200) const;

    /**
     * @brief Mean Reversion Strategy
     * Uses Bollinger Bands or price deviation from mean
     * @param klineData K-line data
     * @param period Period for mean calculation (default: 20)
     * @param stdDev Standard deviation multiplier (default: 2.0)
     * @return Strategy result with signals
     */
    StrategyResult meanReversion(const QVector<StockKLine>& klineData,
                                 int period = 20, double stdDev = 2.0) const;

    /**
     * @brief Momentum Trading Strategy
     * Based on rate of price change
     * @param klineData K-line data
     * @param momentumPeriod Momentum period (default: 10)
     * @param threshold Momentum threshold (default: 5.0%)
     * @return Strategy result with signals
     */
    StrategyResult momentumTrading(const QVector<StockKLine>& klineData,
                                  int momentumPeriod = 10, double threshold = 5.0) const;

    /**
     * @brief Backtest a strategy
     * @param tradingSignals Trading signals
     * @param klineData Historical K-line data
     * @param slippage Slippage percentage (default: 0.1%)
     * @param commission Commission percentage per trade (default: 0.03%)
     * @return Backtest result with performance metrics
     */
    StrategyResult backtestStrategy(const QVector<TradingSignal>& tradingSignals,
                                    const QVector<StockKLine>& klineData,
                                    double slippage = 0.001,
                                    double commission = 0.0003) const;

signals:
    void strategyProgress(int current, int total);
    void strategyCompleted(const StrategyResult& result);

private:
    TechnicalIndicators* indicators_;
    
    // Helper methods
    double calculateSharpeRatio(const QVector<double>& returns) const;
};

