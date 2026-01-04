#include "TechnicalIndicators.h"
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <numeric>

TechnicalIndicators::TechnicalIndicators(QObject *parent)
    : QObject(parent)
{
}

TechnicalIndicators::~TechnicalIndicators() {
}

QVector<IndicatorResult> TechnicalIndicators::calculateSMA(const QVector<StockKLine>& klineData, int period) const {
    QVector<IndicatorResult> results;
    
    if (klineData.isEmpty() || period <= 0 || period > klineData.size()) {
        return results;
    }
    
    for (int i = period - 1; i < klineData.size(); ++i) {
        double sum = 0.0;
        int validCount = 0;
        for (int j = i - period + 1; j <= i; ++j) {
            if (j >= 0 && j < klineData.size() && 
                std::isfinite(klineData[j].close) && klineData[j].close > 0) {
                sum += klineData[j].close;
                validCount++;
            }
        }
        
        if (validCount == 0 || period == 0) continue;  // Skip if no valid data
        
        double sma = sum / validCount;
        if (!std::isfinite(sma) || sma <= 0) continue;  // Skip invalid values
        
        IndicatorResult result;
        result.date = klineData[i].dateTime;
        result.value = sma;
        result.signal = "hold";
        results.append(result);
    }
    
    return results;
}

QVector<IndicatorResult> TechnicalIndicators::calculateEMA(const QVector<StockKLine>& klineData, int period) const {
    QVector<IndicatorResult> results;
    
    if (klineData.isEmpty() || period <= 0 || period > klineData.size()) {
        return results;
    }
    
    // Calculate smoothing factor: α = 2 / (period + 1)
    if (period <= 0) return results;  // Safety check
    double alpha = 2.0 / (period + 1.0);
    if (!std::isfinite(alpha) || alpha <= 0 || alpha > 1) return results;
    
    // Initialize with SMA for first value
    double sum = 0.0;
    int validCount = 0;
    for (int i = 0; i < period; ++i) {
        if (std::isfinite(klineData[i].close) && klineData[i].close > 0) {
            sum += klineData[i].close;
            validCount++;
        }
    }
    
    if (validCount == 0) return results;  // No valid data
    double ema = sum / validCount;
    if (!std::isfinite(ema) || ema <= 0) return results;
    
    IndicatorResult firstResult;
    firstResult.date = klineData[period - 1].dateTime;
    firstResult.value = ema;
    firstResult.signal = "hold";
    results.append(firstResult);
    
    // Calculate EMA for remaining values
    // Formula: EMA = (Close * α) + (Previous EMA * (1 - α))
    for (int i = period; i < klineData.size(); ++i) {
        if (!std::isfinite(klineData[i].close) || klineData[i].close <= 0) {
            // Use previous EMA if current close is invalid
            IndicatorResult result;
            result.date = klineData[i].dateTime;
            result.value = ema;  // Keep previous value
            result.signal = "hold";
            results.append(result);
            continue;
        }
        
        ema = (klineData[i].close * alpha) + (ema * (1.0 - alpha));
        
        // Validate EMA result
        if (!std::isfinite(ema) || ema <= 0) {
            // Fallback to previous value
            ema = results.isEmpty() ? klineData[i].close : results.last().value;
        }
        
        IndicatorResult result;
        result.date = klineData[i].dateTime;
        result.value = ema;
        result.signal = "hold";
        results.append(result);
    }
    
    return results;
}

QVector<IndicatorResult> TechnicalIndicators::calculateRSI(const QVector<StockKLine>& klineData, int period) const {
    QVector<IndicatorResult> results;
    
    if (klineData.size() < period + 1) {
        return results;
    }
    
    // Calculate price changes
    QVector<double> gains;
    QVector<double> losses;
    
    for (int i = 1; i < klineData.size(); ++i) {
        if (!std::isfinite(klineData[i].close) || !std::isfinite(klineData[i - 1].close) ||
            klineData[i].close <= 0 || klineData[i - 1].close <= 0) {
            gains.append(0.0);
            losses.append(0.0);
            continue;
        }
        double change = klineData[i].close - klineData[i - 1].close;
        gains.append(change > 0 ? change : 0.0);
        losses.append(change < 0 ? -change : 0.0);
    }
    
    if (gains.size() < period + 1) return results;  // Not enough data
    
    // Calculate initial average gain and loss
    double avgGain = 0.0;
    double avgLoss = 0.0;
    for (int i = 0; i < period; ++i) {
        avgGain += gains[i];
        avgLoss += losses[i];
    }
    if (period > 0) {
        avgGain /= period;
        avgLoss /= period;
    }
    
    // Validate initial averages
    if (!std::isfinite(avgGain)) avgGain = 0.0;
    if (!std::isfinite(avgLoss)) avgLoss = 0.0;
    
    // Calculate RSI using Wilder's smoothing method
    for (int i = period; i < gains.size(); ++i) {
        // Update averages using Wilder's method
        if (period > 0) {
            avgGain = (avgGain * (period - 1) + gains[i]) / period;
            avgLoss = (avgLoss * (period - 1) + losses[i]) / period;
        }
        
        // Validate updated averages
        if (!std::isfinite(avgGain)) avgGain = 0.0;
        if (!std::isfinite(avgLoss)) avgLoss = 0.0;
        
        // Calculate RS and RSI
        // RSI = 100 - (100 / (1 + RS))
        // RS = Average Gain / Average Loss
        double rs = 0.0;
        if (avgLoss > 1e-10) {  // Avoid division by very small numbers
            rs = avgGain / avgLoss;
        } else if (avgGain > 1e-10) {
            rs = 100.0;  // Very strong upward momentum
        } else {
            rs = 50.0;  // Neutral
        }
        
        if (!std::isfinite(rs) || rs < 0) rs = 50.0;  // Safety check
        
        double rsi = 100.0 - (100.0 / (1.0 + rs));
        
        // Validate RSI
        if (!std::isfinite(rsi) || rsi < 0 || rsi > 100) {
            rsi = 50.0;  // Default to neutral
        }
        
        IndicatorResult result;
        result.date = klineData[i + 1].dateTime;  // +1 because gains starts from index 1
        result.value = rsi;
        
        // Generate signals
        if (rsi > 70) {
            result.signal = "overbought";  // 超买，可能卖出信号
        } else if (rsi < 30) {
            result.signal = "oversold";    // 超卖，可能买入信号
        } else {
            result.signal = "hold";
        }
        
        results.append(result);
    }
    
    return results;
}

TechnicalIndicators::MACDResult TechnicalIndicators::calculateMACD(
    const QVector<StockKLine>& klineData, 
    int fastPeriod, int slowPeriod, int signalPeriod) const {
    
    MACDResult result;
    
    if (klineData.size() < slowPeriod + signalPeriod) {
        return result;
    }
    
    // Calculate fast and slow EMAs
    QVector<IndicatorResult> fastEMA = calculateEMA(klineData, fastPeriod);
    QVector<IndicatorResult> slowEMA = calculateEMA(klineData, slowPeriod);
    
    // Calculate MACD line (fast EMA - slow EMA)
    int minSize = qMin(fastEMA.size(), slowEMA.size());
    for (int i = 0; i < minSize; ++i) {
        IndicatorResult macd;
        macd.date = fastEMA[i].date;
        macd.value = fastEMA[i].value - slowEMA[i].value;
        macd.signal = "hold";
        result.macdLine.append(macd);
    }
    
    // Calculate signal line (EMA of MACD line)
    if (result.macdLine.size() >= signalPeriod) {
        // Convert MACD line to StockKLine format for EMA calculation
        QVector<StockKLine> macdKLine;
        for (const IndicatorResult& macd : result.macdLine) {
            StockKLine kline;
            kline.dateTime = macd.date;
            kline.close = macd.value;
            macdKLine.append(kline);
        }
        
        QVector<IndicatorResult> signalEMA = calculateEMA(macdKLine, signalPeriod);
        result.signalLine = signalEMA;
        
        // Calculate histogram (MACD - Signal)
        int histSize = qMin(result.macdLine.size(), result.signalLine.size());
        for (int i = 0; i < histSize; ++i) {
            IndicatorResult hist;
            hist.date = result.macdLine[i].date;
            hist.value = result.macdLine[i].value - result.signalLine[i].value;
            
            // Generate signal based on histogram
            if (hist.value > 0 && i > 0 && result.histogram.last().value <= 0) {
                hist.signal = "buy";  // MACD crosses above signal line
            } else if (hist.value < 0 && i > 0 && result.histogram.last().value >= 0) {
                hist.signal = "sell";  // MACD crosses below signal line
            } else {
                hist.signal = "hold";
            }
            
            result.histogram.append(hist);
        }
    }
    
    return result;
}

TechnicalIndicators::BollingerBandsResult TechnicalIndicators::calculateBollingerBands(
    const QVector<StockKLine>& klineData, int period, double stdDev) const {
    
    BollingerBandsResult result;
    
    if (klineData.size() < period) {
        return result;
    }
    
    // Calculate SMA (middle band)
    QVector<IndicatorResult> sma = calculateSMA(klineData, period);
    
    // Calculate standard deviation and bands
    for (int i = period - 1; i < klineData.size(); ++i) {
        int smaIndex = i - period + 1;
        if (smaIndex < 0 || smaIndex >= sma.size()) continue;
        
        // Calculate standard deviation
        double mean = sma[smaIndex].value;
        if (!std::isfinite(mean) || mean <= 0) continue;
        
        double variance = 0.0;
        int validCount = 0;
        for (int j = i - period + 1; j <= i; ++j) {
            if (j >= 0 && j < klineData.size() && 
                std::isfinite(klineData[j].close) && klineData[j].close > 0) {
                double diff = klineData[j].close - mean;
                variance += diff * diff;
                validCount++;
            }
        }
        
        if (validCount == 0 || period == 0) continue;
        variance /= validCount;
        
        if (variance < 0 || !std::isfinite(variance)) continue;
        double stdDeviation = std::sqrt(variance);
        if (!std::isfinite(stdDeviation) || stdDeviation < 0) continue;
        
        // Validate stdDev parameter
        if (!std::isfinite(stdDev) || stdDev <= 0) continue;
        
        // Calculate bands
        IndicatorResult upper, middle, lower;
        upper.date = klineData[i].dateTime;
        middle.date = klineData[i].dateTime;
        lower.date = klineData[i].dateTime;
        
        middle.value = mean;
        upper.value = mean + (stdDeviation * stdDev);
        lower.value = mean - (stdDeviation * stdDev);
        
        // Validate band values
        if (!std::isfinite(middle.value) || !std::isfinite(upper.value) || !std::isfinite(lower.value)) {
            continue;
        }
        if (lower.value <= 0 || upper.value <= lower.value) continue;
        
        // Generate signals
        double currentPrice = klineData[i].close;
        if (currentPrice <= lower.value) {
            upper.signal = "buy";   // Price touches lower band (oversold)
            lower.signal = "buy";
        } else if (currentPrice >= upper.value) {
            upper.signal = "sell";  // Price touches upper band (overbought)
            lower.signal = "sell";
        } else {
            upper.signal = "hold";
            lower.signal = "hold";
        }
        middle.signal = "hold";
        
        result.upperBand.append(upper);
        result.middleBand.append(middle);
        result.lowerBand.append(lower);
    }
    
    return result;
}

QVector<IndicatorResult> TechnicalIndicators::calculateVWAP(const QVector<StockKLine>& klineData) const {
    QVector<IndicatorResult> results;
    
    if (klineData.isEmpty()) {
        return results;
    }
    
    double cumulativePriceVolume = 0.0;
    double cumulativeVolume = 0.0;
    
    for (int i = 0; i < klineData.size(); ++i) {
        const StockKLine& kline = klineData[i];
        
        // Validate K-line data
        if (!std::isfinite(kline.close) || kline.close <= 0 ||
            !std::isfinite(kline.volume) || kline.volume < 0) {
            // Skip invalid data, use previous VWAP if available
            if (!results.isEmpty()) {
                IndicatorResult result;
                result.date = kline.dateTime;
                result.value = results.last().value;  // Use previous value
                result.signal = "hold";
                results.append(result);
            }
            continue;
        }
        
        // Typical price = (high + low + close) / 3
        double typicalPrice = 0.0;
        if (std::isfinite(kline.high) && std::isfinite(kline.low) && 
            kline.high > 0 && kline.low > 0) {
            typicalPrice = (kline.high + kline.low + kline.close) / 3.0;
        } else {
            typicalPrice = kline.close;  // Fallback to close price
        }
        
        if (!std::isfinite(typicalPrice) || typicalPrice <= 0) {
            typicalPrice = kline.close;  // Fallback
        }
        
        cumulativePriceVolume += typicalPrice * kline.volume;
        cumulativeVolume += kline.volume;
        
        IndicatorResult result;
        result.date = kline.dateTime;
        
        // Calculate VWAP: VWAP = Σ(Price × Volume) / Σ(Volume)
        if (cumulativeVolume > 0 && std::isfinite(cumulativeVolume)) {
            result.value = cumulativePriceVolume / cumulativeVolume;
            if (!std::isfinite(result.value) || result.value <= 0) {
                // Fallback to close price if VWAP is invalid
                result.value = kline.close;
            }
        } else {
            result.value = kline.close;  // Fallback
        }
        
        result.signal = "hold";
        results.append(result);
    }
    
    return results;
}

QVector<IndicatorResult> TechnicalIndicators::calculateMomentum(const QVector<StockKLine>& klineData, int period) const {
    QVector<IndicatorResult> results;
    
    if (klineData.size() < period + 1 || period <= 0) {
        return results;
    }
    
    // Momentum = Current Close - Close N periods ago
    // Or as rate of change: (Current Close / Close N periods ago - 1) * 100
    for (int i = period; i < klineData.size(); ++i) {
        double currentClose = klineData[i].close;
        double pastClose = klineData[i - period].close;
        
        // Validate prices
        if (!std::isfinite(currentClose) || currentClose <= 0 ||
            !std::isfinite(pastClose) || pastClose <= 0) {
            // Skip invalid data
            continue;
        }
        
        IndicatorResult result;
        result.date = klineData[i].dateTime;
        
        // Calculate momentum as percentage change
        double momentum = ((currentClose / pastClose) - 1.0) * 100.0;
        
        // Validate momentum value
        if (!std::isfinite(momentum)) {
            momentum = 0.0;  // Default to neutral
        }
        
        result.value = momentum;
        
        // Generate signals
        if (result.value > 5.0) {
            result.signal = "buy";   // Strong positive momentum
        } else if (result.value < -5.0) {
            result.signal = "sell";   // Strong negative momentum
        } else {
            result.signal = "hold";
        }
        
        results.append(result);
    }
    
    return results;
}

