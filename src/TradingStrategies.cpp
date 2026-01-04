#include "TradingStrategies.h"
#include "TechnicalIndicators.h"
#include <QDebug>
#include <QMap>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <climits>

TradingStrategies::TradingStrategies(QObject *parent)
    : QObject(parent)
    , indicators_(new TechnicalIndicators(this))
{
}

TradingStrategies::~TradingStrategies() {
}

StrategyResult TradingStrategies::trendFollowing(const QVector<StockKLine>& klineData,
                                                  int fastPeriod, int slowPeriod) const {
    StrategyResult result;
    result.strategyName = "Trend Following";
    
    // Adjust periods if data is insufficient
    int availableData = klineData.size();
    if (availableData < slowPeriod + 1) {
        // If data is insufficient for default periods, use smaller periods
        if (availableData < 50) {
            result.summary = QString("数据不足（仅%1天），无法计算趋势跟随策略（至少需要50天）").arg(availableData);
            return result;
        }
        // Adjust periods proportionally
        slowPeriod = qMin(slowPeriod, availableData - 10);
        fastPeriod = qMin(fastPeriod, slowPeriod / 4);
        if (fastPeriod < 5) fastPeriod = 5;
        if (slowPeriod < 20) slowPeriod = 20;
    }
    
    // Calculate fast and slow moving averages
    QVector<IndicatorResult> fastMA = indicators_->calculateSMA(klineData, fastPeriod);
    QVector<IndicatorResult> slowMA = indicators_->calculateSMA(klineData, slowPeriod);
    
    if (fastMA.isEmpty() || slowMA.isEmpty()) {
        result.summary = "无法计算移动平均线";
        return result;
    }
    
    // Align MA vectors: both start from different points
    // fastMA starts at index (fastPeriod-1) in klineData
    // slowMA starts at index (slowPeriod-1) in klineData
    // We need to compare them at the same time points (starting from slowPeriod-1)
    
    // The overlapping period starts when both MAs are available
    // This is from index (slowPeriod-1) onwards
    int overlapStart = slowPeriod - 1;  // Index in klineData where both MAs are available
    int overlapSize = klineData.size() - overlapStart;
    
    if (overlapSize < 2) {
        result.summary = "数据重叠部分不足，无法计算交叉信号";
        return result;
    }
    
    // Generate signals based on MA crossover
    bool isHolding = false;
    double entryPrice = 0.0;
    
    // Calculate indices in MA vectors for the overlap period
    // fastMA index for overlapStart: (overlapStart - (fastPeriod-1))
    // slowMA index for overlapStart: (overlapStart - (slowPeriod-1)) = 0
    int fastMAStartIdx = overlapStart - (fastPeriod - 1);
    
    for (int i = 1; i < overlapSize; ++i) {
        int dataIndex = overlapStart + i;
        if (dataIndex >= klineData.size()) break;
        
        int fastIdx = fastMAStartIdx + i;
        int slowIdx = i;  // slowMA starts from 0 at overlapStart
        
        if (fastIdx < 0 || fastIdx >= fastMA.size() || slowIdx >= slowMA.size()) {
            continue;
        }
        
        TradingSignal signal;
        signal.date = klineData[dataIndex].dateTime;
        signal.price = klineData[dataIndex].close;
        
        // Golden Cross: Fast MA crosses above Slow MA -> Buy
        // Death Cross: Fast MA crosses below Slow MA -> Sell
        bool fastAboveSlow = fastMA[fastIdx].value > slowMA[slowIdx].value;
        bool fastAboveSlowPrev = (i > 0 && fastIdx > 0) ? 
            (fastMA[fastIdx - 1].value > slowMA[slowIdx - 1].value) : false;
        
        if (fastAboveSlow && !fastAboveSlowPrev && !isHolding) {
            // Golden Cross: Buy signal
            signal.action = "buy";
            signal.confidence = 0.7;
            signal.reason = QString("金叉：%1日均线上穿%2日均线").arg(fastPeriod).arg(slowPeriod);
            isHolding = true;
            entryPrice = signal.price;
        } else if (!fastAboveSlow && fastAboveSlowPrev && isHolding) {
            // Death Cross: Sell signal
            signal.action = "sell";
            signal.confidence = 0.7;
            signal.reason = QString("死叉：%1日均线下穿%2日均线").arg(fastPeriod).arg(slowPeriod);
            isHolding = false;
        } else {
            signal.action = "hold";
            signal.confidence = 0.5;
        }
        
        result.tradingSignals.append(signal);
    }
    
    // Backtest the strategy
    StrategyResult backtestResult = backtestStrategy(result.tradingSignals, klineData);
    result.totalReturn = backtestResult.totalReturn;
    result.totalTrades = backtestResult.totalTrades;
    result.winningTrades = backtestResult.winningTrades;
    result.winRate = backtestResult.winRate;
    result.sharpeRatio = backtestResult.sharpeRatio;
    result.summary = backtestResult.summary;
    result.strategyName = "Trend Following";
    
    return result;
}

StrategyResult TradingStrategies::meanReversion(const QVector<StockKLine>& klineData,
                                                int period, double stdDev) const {
    StrategyResult result;
    result.strategyName = "Mean Reversion";
    
    if (klineData.size() < period) {
        result.summary = "数据不足，无法计算均值回归策略";
        return result;
    }
    
    // Calculate Bollinger Bands
    TechnicalIndicators::BollingerBandsResult bands = indicators_->calculateBollingerBands(klineData, period, stdDev);
    
    if (bands.upperBand.isEmpty() || bands.lowerBand.isEmpty()) {
        result.summary = "无法计算布林带";
        return result;
    }
    
    // Generate signals based on Bollinger Bands
    bool isHolding = false;
    
    for (int i = 0; i < bands.upperBand.size(); ++i) {
        // Find corresponding K-line data
        int dataIndex = -1;
        for (int j = 0; j < klineData.size(); ++j) {
            if (klineData[j].dateTime.date() == bands.upperBand[i].date.date()) {
                dataIndex = j;
                break;
            }
        }
        
        if (dataIndex < 0) continue;
        
        TradingSignal signal;
        signal.date = klineData[dataIndex].dateTime;
        signal.price = klineData[dataIndex].close;
        
        double currentPrice = klineData[dataIndex].close;
        double upperBand = bands.upperBand[i].value;
        double lowerBand = bands.lowerBand[i].value;
        double middleBand = bands.middleBand[i].value;
        
        // Buy when price touches lower band (oversold)
        // Sell when price touches upper band (overbought)
        if (currentPrice <= lowerBand && !isHolding) {
            signal.action = "buy";
            signal.confidence = 0.75;
            signal.reason = QString("价格触及布林带下轨（超卖）");
            isHolding = true;
        } else if (currentPrice >= upperBand && isHolding) {
            signal.action = "sell";
            signal.confidence = 0.75;
            signal.reason = QString("价格触及布林带上轨（超买）");
            isHolding = false;
        } else {
            signal.action = "hold";
            signal.confidence = 0.5;
        }
        
        result.tradingSignals.append(signal);
    }
    
    // Backtest the strategy
    StrategyResult backtestResult = backtestStrategy(result.tradingSignals, klineData);
    result.totalReturn = backtestResult.totalReturn;
    result.totalTrades = backtestResult.totalTrades;
    result.winningTrades = backtestResult.winningTrades;
    result.winRate = backtestResult.winRate;
    result.sharpeRatio = backtestResult.sharpeRatio;
    result.summary = backtestResult.summary;
    result.strategyName = "Mean Reversion";
    
    return result;
}

StrategyResult TradingStrategies::momentumTrading(const QVector<StockKLine>& klineData,
                                                   int momentumPeriod, double threshold) const {
    StrategyResult result;
    result.strategyName = "Momentum Trading";
    
    if (klineData.size() < momentumPeriod + 1) {
        result.summary = "数据不足，无法计算动量交易策略";
        return result;
    }
    
    // Calculate momentum
    QVector<IndicatorResult> momentum = indicators_->calculateMomentum(klineData, momentumPeriod);
    
    if (momentum.isEmpty()) {
        result.summary = "无法计算动量指标";
        return result;
    }
    
    // Generate signals based on momentum
    bool isHolding = false;
    
    for (int i = 0; i < momentum.size(); ++i) {
        // Find corresponding K-line data
        int dataIndex = -1;
        for (int j = 0; j < klineData.size(); ++j) {
            if (klineData[j].dateTime.date() == momentum[i].date.date()) {
                dataIndex = j;
                break;
            }
        }
        
        if (dataIndex < 0) continue;
        
        TradingSignal signal;
        signal.date = klineData[dataIndex].dateTime;
        signal.price = klineData[dataIndex].close;
        
        double momValue = momentum[i].value;
        
        // Buy on strong positive momentum
        // Sell on strong negative momentum
        if (momValue > threshold && !isHolding) {
            signal.action = "buy";
            signal.confidence = 0.7;
            signal.reason = QString("强劲正动量（%1%%）").arg(momValue, 0, 'f', 2);
            isHolding = true;
        } else if (momValue < -threshold && isHolding) {
            signal.action = "sell";
            signal.confidence = 0.7;
            signal.reason = QString("强劲负动量（%1%%）").arg(momValue, 0, 'f', 2);
            isHolding = false;
        } else {
            signal.action = "hold";
            signal.confidence = 0.5;
        }
        
        result.tradingSignals.append(signal);
    }
    
    // Backtest the strategy
    StrategyResult backtestResult = backtestStrategy(result.tradingSignals, klineData);
    result.totalReturn = backtestResult.totalReturn;
    result.totalTrades = backtestResult.totalTrades;
    result.winningTrades = backtestResult.winningTrades;
    result.winRate = backtestResult.winRate;
    result.sharpeRatio = backtestResult.sharpeRatio;
    result.summary = backtestResult.summary;
    result.strategyName = "Momentum Trading";
    
    return result;
}

StrategyResult TradingStrategies::backtestStrategy(const QVector<TradingSignal>& tradingSignals,
                                                   const QVector<StockKLine>& klineData,
                                                   double slippage,
                                                   double commission) const {
    StrategyResult result;
    
    if (tradingSignals.isEmpty() || klineData.isEmpty()) {
        result.summary = "信号或数据为空";
        return result;
    }
    
    // Create a map for quick price lookup
    QMap<QDate, double> priceMap;
    for (const StockKLine& kline : klineData) {
        priceMap[kline.dateTime.date()] = kline.close;
    }
    
    // Simulate trading
    bool isHolding = false;
    double entryPrice = 0.0;
    QDateTime entryTime;
    QVector<double> returns;
    int trades = 0;
    int winningTrades = 0;
    
    // Sort signals by date to ensure chronological order
    QVector<TradingSignal> sortedSignals = tradingSignals;
    std::sort(sortedSignals.begin(), sortedSignals.end(),
              [](const TradingSignal& a, const TradingSignal& b) {
                  return a.date < b.date;
              });
    
    for (const TradingSignal& signal : sortedSignals) {
        QDate signalDate = signal.date.date();
        if (!priceMap.contains(signalDate)) {
            // Try to find nearest date
            QDate nearestDate;
            int minDaysDiff = INT_MAX;
            for (auto it = priceMap.begin(); it != priceMap.end(); ++it) {
                int daysDiff = qAbs(signalDate.daysTo(it.key()));
                if (daysDiff < minDaysDiff && daysDiff <= 5) {  // Allow 5 days tolerance
                    minDaysDiff = daysDiff;
                    nearestDate = it.key();
                }
            }
            if (nearestDate.isValid()) {
                signalDate = nearestDate;
            } else {
                continue;  // Skip if no nearby date found
            }
        }
        
        double currentPrice = priceMap[signalDate];
        
        if (signal.action == "buy" && !isHolding) {
            isHolding = true;
            // Apply slippage: buy at slightly higher price
            entryPrice = currentPrice * (1.0 + slippage);
            entryTime = signal.date;
            // Don't increment trades here - only when we sell
        } else if (signal.action == "sell" && isHolding) {
            isHolding = false;
            if (entryPrice > 0) {
                // Apply slippage: sell at slightly lower price
                double exitPrice = currentPrice * (1.0 - slippage);
                
                // Calculate return after slippage and commission
                double grossReturn = ((exitPrice - entryPrice) / entryPrice) * 100.0;
                // Apply commission on both buy and sell (2 trades)
                double netReturn = grossReturn - (commission * 2.0 * 100.0);
                
                returns.append(netReturn);
                trades++;  // Complete trade (buy + sell)
                
                if (netReturn > 0) {
                    winningTrades++;
                }
            }
            entryPrice = 0.0;
        }
    }
    
    // Handle case where we're still holding at the end
    if (isHolding && entryPrice > 0 && !klineData.isEmpty()) {
        // Close position at last available price (apply slippage)
        double lastPrice = klineData.last().close * (1.0 - slippage);
        double grossReturn = ((lastPrice - entryPrice) / entryPrice) * 100.0;
        // Apply commission on both buy and sell
        double netReturn = grossReturn - (commission * 2.0 * 100.0);
        returns.append(netReturn);
        trades++;
        
        if (netReturn > 0) {
            winningTrades++;
        }
    }
    
    // Calculate metrics
    result.totalTrades = trades;
    result.winningTrades = winningTrades;
    result.winRate = trades > 0 ? (static_cast<double>(winningTrades) / trades) : 0.0;
    
    if (!returns.isEmpty()) {
        result.totalReturn = std::accumulate(returns.begin(), returns.end(), 0.0);
        result.sharpeRatio = calculateSharpeRatio(returns);
    } else {
        result.totalReturn = 0.0;
        result.sharpeRatio = 0.0;
    }
    
    // Generate summary with more details
    QString summaryText = QString(
        "策略回测结果：\n"
        "总交易次数：%1\n"
        "盈利交易：%2\n"
        "胜率：%3%%\n"
        "总收益率：%4%%\n"
        "夏普比率：%5\n"
    )
    .arg(result.totalTrades)
    .arg(result.winningTrades)
    .arg(result.winRate * 100.0, 0, 'f', 1)
    .arg(result.totalReturn, 0, 'f', 2)
    .arg(result.sharpeRatio, 0, 'f', 2);
    
    // Add diagnostic information
    if (result.totalTrades == 0) {
        int buySignals = 0, sellSignals = 0;
        for (const TradingSignal& sig : tradingSignals) {
            if (sig.action == "buy") buySignals++;
            if (sig.action == "sell") sellSignals++;
        }
        summaryText += QString("\n诊断信息：\n生成买入信号：%1个\n生成卖出信号：%2个\n").arg(buySignals).arg(sellSignals);
        if (buySignals > 0 && sellSignals == 0) {
            summaryText += "提示：有买入信号但无卖出信号，可能数据不足或策略未完成交易周期";
        } else if (buySignals == 0) {
            summaryText += "提示：未生成任何买入信号，可能移动平均线未发生交叉";
        }
    }
    
    result.summary = summaryText;
    
    return result;
}

double TradingStrategies::calculateSharpeRatio(const QVector<double>& returns) const {
    if (returns.size() < 2) return 0.0;
    
    // Calculate mean return
    double meanReturn = std::accumulate(returns.begin(), returns.end(), 0.0) / returns.size();
    
    // Calculate standard deviation
    double variance = 0.0;
    for (double ret : returns) {
        variance += (ret - meanReturn) * (ret - meanReturn);
    }
    double stdDev = std::sqrt(variance / returns.size());
    
    // Sharpe Ratio = Mean Return / Std Dev
    // (Assuming risk-free rate = 0 for simplicity)
    return stdDev > 0 ? (meanReturn / stdDev) : 0.0;
}


