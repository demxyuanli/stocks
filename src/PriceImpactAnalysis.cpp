#include "PriceImpactAnalysis.h"
#include <QDebug>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <random>
#include <chrono>

PriceImpactAnalysis::PriceImpactAnalysis(QObject *parent)
    : QObject(parent)
    , minBinSize_(10)  // Reduced from 100 to allow smaller datasets
    , numBins_(20)
    , monteCarloIterations_(100)
    , confidenceThreshold_(0.5)
{
}

PriceImpactAnalysis::~PriceImpactAnalysis() {
}

void PriceImpactAnalysis::setMinBinSize(int minSize) {
    minBinSize_ = qMax(10, minSize);
}

void PriceImpactAnalysis::setNumBins(int numBins) {
    numBins_ = qMax(5, qMin(100, numBins));
}

void PriceImpactAnalysis::setMonteCarloIterations(int iterations) {
    monteCarloIterations_ = qMax(10, qMin(1000, iterations));
}

void PriceImpactAnalysis::setConfidenceThreshold(double threshold) {
    confidenceThreshold_ = qBound(0.0, threshold, 1.0);
}

int PriceImpactAnalysis::getMinBinSize() const {
    return minBinSize_;
}

int PriceImpactAnalysis::getNumBins() const {
    return numBins_;
}

int PriceImpactAnalysis::getMonteCarloIterations() const {
    return monteCarloIterations_;
}

double PriceImpactAnalysis::getConfidenceThreshold() const {
    return confidenceThreshold_;
}

QVector<MarketOrder> PriceImpactAnalysis::convertKLineToOrders(const QVector<StockKLine>& klineData) const {
    QVector<MarketOrder> orders;
    
    // Input validation
    if (klineData.isEmpty()) {
        return orders;
    }
    
    // Convert K-line data to market orders
    // Note: This is a simplified simulation. Real order flow is more complex.
    // For each K-line, we simulate buy/sell orders based on price movement
    // If close > open: more buy orders, if close < open: more sell orders
    for (int i = 0; i < klineData.size(); ++i) {
        const StockKLine& kline = klineData[i];
        
        // Validate K-line data
        if (kline.volume <= 0 || kline.open <= 0 || kline.close <= 0 || 
            kline.high <= 0 || kline.low <= 0) {
            qWarning() << "convertKLineToOrders: Skipping invalid K-line at index" << i;
            continue;
        }
        
        // Validate price consistency
        if (kline.low > kline.high || kline.open < kline.low || kline.open > kline.high ||
            kline.close < kline.low || kline.close > kline.high) {
            qWarning() << "convertKLineToOrders: Invalid price range in K-line at index" << i;
            continue;
        }
        
        // Calculate timestamp (days since first data point)
        double baseTimestamp = klineData[0].dateTime.toSecsSinceEpoch();
        double timestamp = kline.dateTime.toSecsSinceEpoch() - baseTimestamp;
        
        if (!std::isfinite(timestamp) || timestamp < 0.0) {
            qWarning() << "convertKLineToOrders: Invalid timestamp at index" << i;
            continue;
        }
        
        // Determine sign based on price movement
        // Improved logic: consider multiple factors for better order flow simulation
        int sign = 1;  // Default buy
        double orderIntensity = 1.0;  // Order intensity multiplier
        
        if (i > 0) {
            // Factor 1: Interday price change (close vs previous close)
            double priceChange = kline.close - klineData[i-1].close;
            double priceChangePercent = klineData[i-1].close > 0 ? 
                priceChange / klineData[i-1].close : 0.0;
            
            // Factor 2: Intraday price change (close vs open)
            double intradayChange = kline.close - kline.open;
            double intradayChangePercent = kline.open > 0 ? 
                intradayChange / kline.open : 0.0;
            
            // Factor 3: Price range (high-low) relative to previous day
            double priceRange = kline.high - kline.low;
            double prevPriceRange = klineData[i-1].high - klineData[i-1].low;
            double rangeRatio = prevPriceRange > 0 ? priceRange / prevPriceRange : 1.0;
            
            // Factor 4: Volume relative to average
            double avgVolume = 0.0;
            int lookback = qMin(10, i);
            for (int j = qMax(0, i - lookback); j < i; ++j) {
                avgVolume += klineData[j].volume;
            }
            avgVolume = lookback > 0 ? avgVolume / lookback : kline.volume;
            double volumeRatio = avgVolume > 0 ? kline.volume / avgVolume : 1.0;
            
            // Combined signal: weighted combination of factors
            // Stronger signals (larger price changes, higher volume) -> more intense orders
            double combinedSignal = (priceChangePercent * 0.4) + 
                                   (intradayChangePercent * 0.3) + 
                                   ((rangeRatio - 1.0) * 0.1) +
                                   ((volumeRatio - 1.0) * 0.2);
            
            sign = (combinedSignal >= 0) ? 1 : -1;
            orderIntensity = qBound(0.5, 1.0 + std::abs(combinedSignal) * 2.0, 3.0);  // Intensity: 0.5-3.0
        } else {
            // First day: use open vs close
            sign = (kline.close >= kline.open) ? 1 : -1;
            orderIntensity = 1.0;
        }
        
        // Create orders proportional to volume
        // Split volume into multiple orders (simulate order flow)
        // Improved: use adaptive divisor based on volume magnitude and order intensity
        // For large volumes or high intensity, create more orders; for small volumes, fewer orders
        double baseVolumeDivisor = 100.0;  // Base divisor
        if (kline.volume > 1000000) {
            baseVolumeDivisor = 1000.0;  // Large volume: more orders
        } else if (kline.volume < 10000) {
            baseVolumeDivisor = 10.0;  // Small volume: fewer orders
        }
        
        // Adjust divisor based on order intensity
        double volumeDivisor = baseVolumeDivisor / orderIntensity;
        
        int numOrders = qMax(1, static_cast<int>(kline.volume / volumeDivisor));
        if (numOrders > 200) numOrders = 200;  // Cap at 200 orders per K-line
        double orderVolume = kline.volume / numOrders;
        
        // Validate order volume
        if (orderVolume <= 0 || !std::isfinite(orderVolume)) {
            qWarning() << "convertKLineToOrders: Invalid orderVolume at index" << i;
            continue;
        }
        
        // Distribute orders throughout the day with slight price variation
        // This simulates real order flow where prices vary slightly
        double priceRange = kline.high - kline.low;
        double priceVariation = priceRange > 0 ? priceRange * 0.1 : 0.0;  // 10% of range
        
        for (int j = 0; j < numOrders; ++j) {
            MarketOrder order;
            
            // Spread orders throughout the day
            // Use a more realistic distribution (more orders at market open/close)
            double timeProgress = static_cast<double>(j) / numOrders;  // 0.0 to 1.0
            // Simulate U-shaped distribution (more activity at open/close)
            // timeWeight could be used to adjust order volume based on time, but currently not used
            // double timeWeight = 1.0 + 0.5 * (1.0 - 2.0 * std::abs(timeProgress - 0.5));
            order.timestamp = timestamp + (timeProgress * 0.9);  // Spread over 90% of day
            
            order.sign = sign;
            
            // Vary order volume slightly (simulate different order sizes)
            double volumeVariation = 0.8 + (QRandomGenerator::global()->bounded(40)) / 100.0;  // 0.8-1.2
            order.volume = orderVolume * volumeVariation;
            
            // Vary price slightly within the day's range
            // Orders closer to high/low prices based on sign
            double priceBase = (kline.open + kline.close) / 2.0;
            double priceOffset = (sign > 0) ? 
                priceVariation * (0.3 + timeProgress * 0.4) :  // Buy orders: slightly higher
                -priceVariation * (0.3 + timeProgress * 0.4);   // Sell orders: slightly lower
            order.price = priceBase + priceOffset;
            
            // Clamp price to valid range
            order.price = qBound(kline.low, order.price, kline.high);
            
            // Validate order
            if (std::isfinite(order.price) && order.price > 0 && 
                std::isfinite(order.volume) && order.volume > 0 &&
                std::isfinite(order.timestamp) && order.timestamp >= 0) {
                orders.append(order);
            }
        }
    }
    
    return orders;
}

QVector<MetaOrder> PriceImpactAnalysis::identifyMetaOrders(const QVector<MarketOrder>& orders) const {
    QVector<MetaOrder> metaorders;
    
    if (orders.isEmpty()) {
        return metaorders;
    }
    
    // Sort orders by timestamp
    QVector<MarketOrder> sortedOrders = orders;
    std::sort(sortedOrders.begin(), sortedOrders.end(), 
              [](const MarketOrder& a, const MarketOrder& b) {
                  return a.timestamp < b.timestamp;
              });
    
    MetaOrder current;
    current.start_time = sortedOrders[0].timestamp;
    current.epsilon = sortedOrders[0].sign;
    current.Q = std::abs(sortedOrders[0].volume);
    current.delta_p = 0.0;
    
    for (int i = 1; i < sortedOrders.size(); ++i) {
        if (sortedOrders[i].sign == current.epsilon) {
            // Same sign, aggregate
            current.Q += std::abs(sortedOrders[i].volume);
        } else {
            // Different sign, end current metaorder
            current.end_time = sortedOrders[i-1].timestamp;
            metaorders.append(current);
            
            // Start new metaorder
            current.start_time = sortedOrders[i].timestamp;
            current.epsilon = sortedOrders[i].sign;
            current.Q = std::abs(sortedOrders[i].volume);
            current.delta_p = 0.0;
        }
    }
    
    // Add last metaorder
    if (current.Q > 0) {
        current.end_time = sortedOrders.back().timestamp;
        metaorders.append(current);
    }
    
    return metaorders;
}

void PriceImpactAnalysis::computePriceImpacts(QVector<MetaOrder>& metaorders, 
                                               const QVector<StockKLine>& klineData) const {
    if (klineData.isEmpty() || metaorders.isEmpty()) {
        return;
    }
    
    // Create price time series from K-line data
    QVector<QPair<double, double>> priceSeries;  // {timestamp, mid_price}
    double baseTimestamp = klineData[0].dateTime.toSecsSinceEpoch();
    
    for (const StockKLine& kline : klineData) {
        double timestamp = kline.dateTime.toSecsSinceEpoch() - baseTimestamp;
        double midPrice = (kline.open + kline.close) / 2.0;
        priceSeries.append(qMakePair(timestamp, midPrice));
    }
    
    // Compute price impact for each metaorder
    for (auto& mo : metaorders) {
        // Find price at start_time
        double p_start = 0.0;
        for (const auto& ps : priceSeries) {
            if (ps.first >= mo.start_time) {
                p_start = ps.second;
                break;
            }
        }
        
        // Find price at end_time
        double p_end = 0.0;
        for (int i = priceSeries.size() - 1; i >= 0; --i) {
            if (priceSeries[i].first <= mo.end_time) {
                p_end = priceSeries[i].second;
                break;
            }
        }
        
        // If not found, use closest
        if (p_start == 0.0 && !priceSeries.isEmpty()) {
            p_start = priceSeries[0].second;
        }
        if (p_end == 0.0 && !priceSeries.isEmpty()) {
            p_end = priceSeries.back().second;
        }
        
        mo.delta_p = p_end - p_start;
    }
}

void PriceImpactAnalysis::normalizeImpacts(QVector<MetaOrder>& metaorders, 
                                            double V_D, double sigma_D) const {
    if (V_D <= 0 || sigma_D <= 0) {
        qWarning() << "normalizeImpacts: Invalid V_D or sigma_D:" << V_D << sigma_D;
        return;
    }
    
    for (auto& mo : metaorders) {
        if (mo.Q > 0 && V_D > 0) {
            mo.Q /= V_D;
        }
        if (sigma_D > 0) {
            mo.delta_p /= sigma_D;
        }
    }
    
    qDebug() << "normalizeImpacts: Normalized" << metaorders.size() << "metaorders";
    if (!metaorders.isEmpty()) {
        double minQ = metaorders[0].Q;
        double maxQ = metaorders[0].Q;
        for (const auto& mo : metaorders) {
            if (mo.Q > 0) {
                minQ = qMin(minQ, mo.Q);
                maxQ = qMax(maxQ, mo.Q);
            }
        }
        qDebug() << "normalizeImpacts: Q range after normalization:" << minQ << "to" << maxQ;
    }
}

QVector<BinAverage> PriceImpactAnalysis::binAverages(const QVector<MetaOrder>& metaorders) const {
    QVector<BinAverage> binAvgs;
    
    if (metaorders.isEmpty()) {
        qWarning() << "binAverages: No metaorders provided";
        return binAvgs;
    }
    
    // Collect I(Q) = epsilon * delta_p | Q
    QVector<QPair<double, double>> data;
    int skipped = 0;
    for (const auto& mo : metaorders) {
        if (mo.Q > 0 && std::isfinite(mo.Q) && std::isfinite(mo.delta_p)) {
            double I = mo.epsilon * mo.delta_p;
            if (std::isfinite(I)) {
                data.append(qMakePair(mo.Q, I));
            } else {
                skipped++;
            }
        } else {
            skipped++;
        }
    }
    
    if (skipped > 0) {
        qDebug() << "binAverages: Skipped" << skipped << "invalid data points";
    }
    
    if (data.isEmpty()) {
        qWarning() << "binAverages: No valid data points (Q > 0 and finite)";
        return binAvgs;
    }
    
    // Sort by Q
    std::sort(data.begin(), data.end(), 
              [](const QPair<double, double>& a, const QPair<double, double>& b) {
                  return a.first < b.first;
              });
    
    // Dynamic adjustment of minBinSize and numBins based on data size
    int effectiveMinBinSize = minBinSize_;
    int effectiveNumBins = numBins_;
    
    // Calculate minimum required data points
    int minRequiredData = minBinSize_ * numBins_;
    if (data.size() < minRequiredData) {
        // If we don't have enough data, reduce minBinSize and/or numBins
        if (data.size() >= numBins_ * 3) {
            // Can still use all bins, just reduce minBinSize
            effectiveMinBinSize = qMax(1, data.size() / (numBins_ * 2));
        } else {
            // Need to reduce both
            effectiveNumBins = qMax(3, data.size() / 3);
            effectiveMinBinSize = qMax(1, data.size() / (effectiveNumBins * 2));
        }
        qDebug() << "binAverages: Adjusted minBinSize from" << minBinSize_ << "to" << effectiveMinBinSize
                 << "and numBins from" << numBins_ << "to" << effectiveNumBins
                 << "due to limited data (" << data.size() << "points)";
    }
    
    // Log bins: find min/max log Q
    double min_Q = data.front().first;
    double max_Q = data.back().first;
    
    if (min_Q <= 0 || max_Q <= 0 || min_Q >= max_Q) {
        qWarning() << "binAverages: Invalid Q range:" << min_Q << "to" << max_Q;
        return binAvgs;
    }
    
    double min_logQ = std::log(min_Q);
    double max_logQ = std::log(max_Q);
    
    if (max_logQ <= min_logQ) {
        qWarning() << "binAverages: Invalid log Q range";
        return binAvgs;
    }
    
    double bin_width = (max_logQ - min_logQ) / effectiveNumBins;
    
    // Use equal-sized bins instead of log bins if data is too sparse
    // Or use adaptive binning
    QVector<QVector<QPair<double, double>>> bins_data(effectiveNumBins);
    
    // Distribute data into bins
    for (const auto& d : data) {
        if (d.first <= 0) continue;
        
        double logQ = std::log(d.first);
        // Calculate which bin this data point belongs to
        int binIndex = static_cast<int>((logQ - min_logQ) / bin_width);
        binIndex = qBound(0, binIndex, effectiveNumBins - 1);
        bins_data[binIndex].append(d);
    }
    
    // Calculate averages for each bin
    for (int i = 0; i < bins_data.size(); ++i) {
        const auto& binData = bins_data[i];
        if (binData.size() >= effectiveMinBinSize) {
            double avg_Q = 0.0, avg_I = 0.0;
            for (const auto& d : binData) {
                avg_Q += d.first;
                avg_I += d.second;
            }
            avg_Q /= binData.size();
            avg_I /= binData.size();
            
            BinAverage ba;
            ba.avgQ = avg_Q;
            ba.avgI = avg_I;
            ba.count = binData.size();
            binAvgs.append(ba);
        }
    }
    
    // If still not enough bins, try with even smaller minBinSize
    if (binAvgs.size() < 3 && data.size() >= 9) {
        qDebug() << "binAverages: Retrying with minBinSize=1 to get at least 3 bins";
        effectiveMinBinSize = 1;
        binAvgs.clear();
        
        for (int i = 0; i < bins_data.size(); ++i) {
            const auto& binData = bins_data[i];
            if (binData.size() >= effectiveMinBinSize) {
                double avg_Q = 0.0, avg_I = 0.0;
                for (const auto& d : binData) {
                    avg_Q += d.first;
                    avg_I += d.second;
                }
                avg_Q /= binData.size();
                avg_I /= binData.size();
                
                BinAverage ba;
                ba.avgQ = avg_Q;
                ba.avgI = avg_I;
                ba.count = binData.size();
                binAvgs.append(ba);
            }
        }
    }
    
    qDebug() << "binAverages: Generated" << binAvgs.size() << "bins from" << data.size() << "data points";
    
    return binAvgs;
}

PowerLawFit PriceImpactAnalysis::fitPowerLaw(const QVector<BinAverage>& bins) const {
    PowerLawFit fit;
    fit.c = 1.0;
    fit.delta = 0.5;
    fit.r_squared = 0.0;
    fit.error_bar = 0.0;
    
    if (bins.size() < 3) {
        return fit;
    }
    
    // Use logarithmic linear regression: log(I) = log(c) + delta * log(Q)
    // This is more stable than nonlinear fitting
    QVector<QPair<double, double>> logData;
    for (const auto& ba : bins) {
        if (ba.avgQ > 0 && ba.avgI != 0 && std::isfinite(ba.avgQ) && std::isfinite(ba.avgI)) {
            double logQ = std::log(ba.avgQ);
            double logI = std::log(std::abs(ba.avgI));
            if (std::isfinite(logQ) && std::isfinite(logI)) {
                logData.append(qMakePair(logQ, logI));
            }
        }
    }
    
    if (logData.size() < 3) {
        qWarning() << "fitPowerLaw: Insufficient valid log data points";
        return fit;
    }
    
    // Linear regression: y = a + b*x, where y = log(I), x = log(Q)
    // b = delta, a = log(c)
    double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_x2 = 0.0;
    int n = logData.size();
    
    for (const auto& d : logData) {
        double x = d.first;  // log(Q)
        double y = d.second; // log(I)
        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
    }
    
    // Calculate slope (delta) and intercept (log(c))
    double denominator = n * sum_x2 - sum_x * sum_x;
    if (std::abs(denominator) < 1e-10) {
        qWarning() << "fitPowerLaw: Singular matrix in linear regression";
        return fit;
    }
    
    double delta = (n * sum_xy - sum_x * sum_y) / denominator;
    double log_c = (sum_y - delta * sum_x) / n;
    double c = std::exp(log_c);
    
    // Clamp delta to reasonable range
    delta = qBound(0.1, delta, 2.0);
    
    fit.c = c;
    fit.delta = delta;
    
    // Calculate R-squared in log space
    double mean_logI = sum_y / n;
    double ss_res = 0.0;
    double ss_tot = 0.0;
    
    for (const auto& d : logData) {
        double x = d.first;
        double y_obs = d.second;
        double y_pred = log_c + delta * x;
        ss_res += (y_obs - y_pred) * (y_obs - y_pred);
        ss_tot += (y_obs - mean_logI) * (y_obs - mean_logI);
    }
    
    if (ss_tot > 0) {
        fit.r_squared = 1.0 - (ss_res / ss_tot);
    }
    
    // Calculate standard error of delta
    double sse = ss_res;  // Sum of squared errors
    double mse = sse / (n - 2);  // Mean squared error (degrees of freedom = n-2)
    double se_delta = std::sqrt(mse / (sum_x2 - sum_x * sum_x / n));
    fit.error_bar = se_delta;
    
    qDebug() << "fitPowerLaw: Fitted I(Q) = " << c << " * Q^" << delta 
             << ", R² = " << fit.r_squared << ", SE(delta) = " << se_delta;
    
    return fit;
}

double PriceImpactAnalysis::estimateDeltaError(const QVector<MarketOrder>& orders,
                                               const QVector<StockKLine>& klineData,
                                               double V_D, double sigma_D) const {
    // The error bar is now calculated directly in fitPowerLaw using standard error
    // This function is kept for backward compatibility but returns 0
    // The actual error_bar is set in fitPowerLaw
    Q_UNUSED(orders);
    Q_UNUSED(klineData);
    Q_UNUSED(V_D);
    Q_UNUSED(sigma_D);
    return 0.0;
}

double PriceImpactAnalysis::calculateDailyVolume(const QVector<StockKLine>& klineData) const {
    if (klineData.isEmpty()) {
        return 0.0;
    }
    
    double totalVolume = 0.0;
    for (const auto& kline : klineData) {
        totalVolume += kline.volume;
    }
    
    // Average daily volume
    return totalVolume / klineData.size();
}

double PriceImpactAnalysis::calculateDailyVolatility(const QVector<StockKLine>& klineData) const {
    if (klineData.isEmpty()) {
        return 0.0;
    }
    
    // According to the paper (Appendix D), daily volatility sigma_D is defined as
    // the difference between daily high and low prices (Parkinson estimator)
    // This is different from return-based volatility
    QVector<double> dailyRanges;
    for (const StockKLine& kline : klineData) {
        if (kline.high > kline.low && kline.low > 0) {
            // Daily range: (high - low) / low (normalized)
            double dailyRange = (kline.high - kline.low) / kline.low;
            dailyRanges.append(dailyRange);
        }
    }
    
    if (dailyRanges.isEmpty()) {
        return 0.0;
    }
    
    // Calculate average daily volatility
    double sumRange = 0.0;
    for (double range : dailyRanges) {
        sumRange += range;
    }
    double avgDailyVolatility = sumRange / dailyRanges.size();
    
    return avgDailyVolatility;
}

PriceImpactAnalysisResult PriceImpactAnalysis::analyze(const StockData& stockData, int minOrdersPerBin) {
    PriceImpactAnalysisResult result;
    result.stockCode = stockData.getStockInfo().code;
    result.analysisTime = QDateTime::currentDateTime();
    
    // Input validation: analysis parameters
    if (minBinSize_ < 1 || minBinSize_ > 1000) {
        result.summary = QString("错误: 最小分箱大小无效 (%1)，应在1-1000之间").arg(minBinSize_);
        return result;
    }
    if (numBins_ < 3 || numBins_ > 100) {
        result.summary = QString("错误: 分箱数量无效 (%1)，应在3-100之间").arg(numBins_);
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
    
    // Calculate daily statistics
    result.dailyVolume = calculateDailyVolume(klineData);
    result.dailyVolatility = calculateDailyVolatility(klineData);
    
    // Validate calculated statistics
    if (!std::isfinite(result.dailyVolume) || result.dailyVolume <= 0) {
        result.summary = QString("错误: 无效的日均成交量 (%1)").arg(result.dailyVolume);
        return result;
    }
    if (!std::isfinite(result.dailyVolatility) || result.dailyVolatility <= 0) {
        result.summary = QString("错误: 无效的日波动率 (%1)").arg(result.dailyVolatility);
        return result;
    }
    // Validate reasonable ranges
    if (result.dailyVolatility > 1.0) {
        qWarning() << "PriceImpactAnalysis: Unusually high volatility:" << result.dailyVolatility;
    }
    
    // Convert K-line data to market orders
    QVector<MarketOrder> orders = convertKLineToOrders(klineData);
    qDebug() << "PriceImpactAnalysis: Generated" << orders.size() << "orders from" << klineData.size() << "K-line records";
    
    if (orders.size() < 10) {
        result.summary = QString("错误: 订单数量不足 (%1 < 10)。需要更多K线数据。").arg(orders.size());
        return result;
    }
    
    emit analysisProgress(10, 100);
    
    // Identify metaorders
    QVector<MetaOrder> metaorders = identifyMetaOrders(orders);
    result.totalMetaOrders = metaorders.size();
    
    if (metaorders.isEmpty()) {
        result.summary = "错误: 未能识别出元订单";
        return result;
    }
    
    emit analysisProgress(30, 100);
    
    // Compute price impacts
    computePriceImpacts(metaorders, klineData);
    
    // Calculate impact statistics
    double sumImpact = 0.0;
    double maxImpact = 0.0;
    for (const auto& mo : metaorders) {
        double impact = std::abs(mo.epsilon * mo.delta_p);
        sumImpact += impact;
        maxImpact = qMax(maxImpact, impact);
    }
    result.avgImpact = sumImpact / metaorders.size();
    result.maxImpact = maxImpact;
    
    emit analysisProgress(50, 100);
    
    // Normalize impacts
    normalizeImpacts(metaorders, result.dailyVolume, result.dailyVolatility);
    result.metaOrders = metaorders;
    
    qDebug() << "PriceImpactAnalysis: After normalization, metaorders count:" << metaorders.size();
    if (!metaorders.isEmpty()) {
        qDebug() << "PriceImpactAnalysis: Q range:" << metaorders.front().Q << "to" << metaorders.back().Q;
    }
    
    // Bin averages
    QVector<BinAverage> bins = binAverages(metaorders);
    
    qDebug() << "PriceImpactAnalysis: Generated" << bins.size() << "bins";
    
    if (bins.size() < 3) {
        QString errorMsg = QString("错误: 分箱数量不足 (%1 < 3)。").arg(bins.size());
        errorMsg += QString("元订单总数: %1, 日均成交量: %2, 日波动率: %3。")
                   .arg(result.totalMetaOrders)
                   .arg(result.dailyVolume, 0, 'f', 2)
                   .arg(result.dailyVolatility, 0, 'f', 6);
        errorMsg += "建议减少最小分箱大小或增加数据量。";
        result.summary = errorMsg;
        qWarning() << errorMsg;
        return result;
    }
    
    emit analysisProgress(70, 100);
    
    // Fit power law
    result.impactFit = fitPowerLaw(bins);
    
    emit analysisProgress(85, 100);
    
    // Error bar is already calculated in fitPowerLaw using standard error from linear regression
    // No additional Monte Carlo estimation needed
    
    emit analysisProgress(95, 100);
    
    // Calculate confidence based on R-squared and relative error
    // Higher R² and lower relative error (error_bar/delta) means higher confidence
    double relativeError = (result.impactFit.delta > 0) ? 
                           (result.impactFit.error_bar / std::abs(result.impactFit.delta)) : 1.0;
    double confidenceFromR2 = qBound(0.0, result.impactFit.r_squared, 1.0);
    double confidenceFromError = qBound(0.0, 1.0 - relativeError, 1.0);
    result.confidence = qBound(0.0, (confidenceFromR2 + confidenceFromError) / 2.0, 1.0);
    
    // Generate summary
    result.summary = generateSummary(result);
    
    emit analysisProgress(100, 100);
    emit analysisCompleted(result);
    
    return result;
}

QString PriceImpactAnalysis::generateSummary(const PriceImpactAnalysisResult& result) const {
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
    
    summary += "<h1>价格影响分析结果</h1>";
    summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
               .arg(result.stockCode)
               .arg(result.analysisTime.toString("yyyy-MM-dd hh:mm:ss"));
    
    // 元订单统计 - 使用表格
    summary += "<h2>元订单统计</h2>";
    summary += "<table><tr><th>指标</th><th>数值</th></tr>";
    summary += QString("<tr><td>元订单总数</td><td><span class='highlight'>%1</span></td></tr>")
               .arg(result.totalMetaOrders);
    summary += QString("<tr><td>平均价格影响</td><td><span class='highlight'>%1</span></td></tr>")
               .arg(QString::number(result.avgImpact, 'f', 6));
    summary += QString("<tr><td>最大价格影响</td><td><span class='highlight'>%1</span></td></tr>")
               .arg(QString::number(result.maxImpact, 'f', 6));
    summary += "</table>";
    
    // 市场统计 - 使用表格
    summary += "<h2>市场统计</h2>";
    summary += "<table><tr><th>指标</th><th>数值</th><th>说明</th></tr>";
    summary += QString("<tr><td>日均成交量 (V_D)</td><td><span class='highlight'>%1</span></td><td class='info'>平均每日交易量</td></tr>")
               .arg(QString::number(result.dailyVolume, 'f', 2));
    summary += QString("<tr><td>日波动率 (sigma_D)</td><td><span class='highlight'>%1</span></td><td class='info'>价格波动程度</td></tr>")
               .arg(QString::number(result.dailyVolatility, 'f', 6));
    summary += "</table>";
    
    // 幂律拟合 - 使用表格
    summary += "<h2>幂律拟合: I(Q) = c × Q^delta</h2>";
    summary += "<table><tr><th>参数</th><th>数值</th><th>说明</th></tr>";
    summary += QString("<tr><td>系数 (c)</td><td><span class='highlight'>%1</span></td><td class='info'>比例常数</td></tr>")
               .arg(QString::number(result.impactFit.c, 'f', 6));
    summary += QString("<tr><td>指数 (delta)</td><td><span class='highlight'>%1 ± %2</span></td><td class='info'>幂律指数，反映价格影响与交易量的关系</td></tr>")
               .arg(QString::number(result.impactFit.delta, 'f', 4))
               .arg(QString::number(result.impactFit.error_bar, 'f', 4));
    summary += QString("<tr><td>决定系数 (R²)</td><td><span class='highlight'>%1</span></td><td class='info'>拟合优度，越接近1越好</td></tr>")
               .arg(QString::number(result.impactFit.r_squared, 'f', 4));
    summary += QString("<tr><td>置信度</td><td><span class='highlight'>%1</span></td><td class='info'>分析结果的可信程度</td></tr>")
               .arg(QString::number(result.confidence, 'f', 4));
    summary += "</table>";
    
    // 结果解释 - 使用表格
    summary += "<h2>结果解释</h2>";
    QString deltaClass = "neutral";
    QString deltaText = "平方根缩放 (delta ≈ 0.5)";
    QString deltaDesc = "符合理论上的平方根市场影响定律，这是市场微观结构中的经典规律。";
    
    if (result.impactFit.delta < 0.4) {
        deltaClass = "negative";
        deltaText = "次线性影响 (delta < 0.5)";
        deltaDesc = "表明市场影响小于平方根缩放规律，大额订单的价格影响相对较小。";
    } else if (result.impactFit.delta > 0.6) {
        deltaClass = "positive";
        deltaText = "超线性影响 (delta > 0.5)";
        deltaDesc = "表明市场影响大于平方根缩放规律，大额订单的价格影响相对较大。";
    }
    
    summary += QString("<table><tr><th>类型</th><th>评价</th></tr>");
    summary += QString("<tr><td>影响类型</td><td><span class='%1'>%2</span></td></tr>")
               .arg(deltaClass).arg(deltaText);
    summary += QString("<tr><td colspan='2' class='info'>%1</td></tr>").arg(deltaDesc);
    summary += "</table>";
    
    // 拟合质量评估 - 使用表格
    summary += "<h3>拟合质量评估</h3>";
    QString r2Color = result.impactFit.r_squared < 0.3 ? "negative" : 
                     (result.impactFit.r_squared < 0.6 ? "neutral" : "positive");
    QString r2Text = result.impactFit.r_squared < 0.3 ? "较低 (R² < 0.3)" :
                    (result.impactFit.r_squared < 0.6 ? "中等 (0.3 ≤ R² < 0.6)" : "良好 (R² ≥ 0.6)");
    QString r2Desc = result.impactFit.r_squared < 0.3 ? "数据拟合度较差，幂律关系不明显。建议增加数据量或检查数据质量" :
                    (result.impactFit.r_squared < 0.6 ? "数据拟合度一般，存在一定的幂律关系，但结果仅供参考" : "数据拟合度较好，幂律关系明显，结果较为可靠");
    
    summary += QString("<table><tr><th>指标</th><th>评价</th></tr>");
    summary += QString("<tr><td>拟合质量</td><td><span class='%1'>%2</span></td></tr>")
               .arg(r2Color).arg(r2Text);
    summary += QString("<tr><td colspan='2' class='info'>%1</td></tr>").arg(r2Desc);
    summary += "</table>";
    
    // 综合分析结论
    summary += "<h2>综合分析结论</h2>";
    
    summary += "<h3>市场微观结构特征</h3><ul>";
    if (result.impactFit.delta < 0.4) {
        summary += "<li>该股票表现出<span class='negative'>次线性价格影响</span>特征。</li>";
        summary += "<li>大额订单对价格的影响相对较小，市场流动性较好。</li>";
        summary += "<li>适合大额交易，执行成本相对较低。</li>";
    } else if (result.impactFit.delta > 0.6) {
        summary += "<li>该股票表现出<span class='positive'>超线性价格影响</span>特征。</li>";
        summary += "<li>大额订单对价格的影响相对较大，市场深度可能不足。</li>";
        summary += "<li>大额交易需谨慎，建议分批执行以降低市场冲击。</li>";
    } else {
        summary += "<li>该股票符合经典的<span class='highlight'>平方根市场影响定律</span>。</li>";
        summary += "<li>价格影响与订单规模的平方根成正比，这是市场微观结构中的经典规律。</li>";
        summary += "<li>市场行为符合理论预期，流动性特征正常。</li>";
    }
    summary += "</ul>";
    
    summary += "<h3>交易建议</h3><ul>";
    if (result.avgImpact < 0.01) {
        summary += "<li>平均价格影响<span class='negative'>较小</span>，市场流动性良好。</li>";
        summary += "<li>可以相对自由地进行交易，市场冲击成本较低。</li>";
    } else if (result.avgImpact < 0.05) {
        summary += "<li>平均价格影响<span class='neutral'>中等</span>，需要注意交易规模。</li>";
        summary += "<li>建议合理控制单笔交易量，避免对市场造成过大冲击。</li>";
    } else {
        summary += "<li>平均价格影响<span class='positive'>较大</span>，市场深度可能不足。</li>";
        summary += "<li>大额交易需特别谨慎，建议采用算法交易或分批执行策略。</li>";
    }
    summary += "<li class='info'>以上分析基于历史数据，实际交易时还需考虑市场环境、流动性等因素。</li>";
    summary += "<li class='info'>投资有风险，决策需谨慎。</li></ul>";
    
    summary += "</body></html>";
    return summary;
}

QJsonObject PriceImpactAnalysisResult::toJson() const {
    QJsonObject obj;
    obj["stockCode"] = stockCode;
    obj["analysisTime"] = analysisTime.toString(Qt::ISODate);
    obj["totalMetaOrders"] = totalMetaOrders;
    obj["dailyVolume"] = dailyVolume;
    obj["dailyVolatility"] = dailyVolatility;
    obj["avgImpact"] = avgImpact;
    obj["maxImpact"] = maxImpact;
    obj["confidence"] = confidence;
    obj["summary"] = summary;
    
    QJsonObject fitObj;
    fitObj["c"] = impactFit.c;
    fitObj["delta"] = impactFit.delta;
    fitObj["r_squared"] = impactFit.r_squared;
    fitObj["error_bar"] = impactFit.error_bar;
    obj["impactFit"] = fitObj;
    
    QJsonArray metaArray;
    for (const auto& mo : metaOrders) {
        QJsonObject moObj;
        moObj["Q"] = mo.Q;
        moObj["epsilon"] = mo.epsilon;
        moObj["delta_p"] = mo.delta_p;
        moObj["start_time"] = mo.start_time;
        moObj["end_time"] = mo.end_time;
        metaArray.append(moObj);
    }
    obj["metaOrders"] = metaArray;
    
    return obj;
}

PriceImpactAnalysisResult PriceImpactAnalysisResult::fromJson(const QJsonObject& obj) {
    PriceImpactAnalysisResult result;
    result.stockCode = obj["stockCode"].toString();
    result.analysisTime = QDateTime::fromString(obj["analysisTime"].toString(), Qt::ISODate);
    result.totalMetaOrders = obj["totalMetaOrders"].toInt();
    result.dailyVolume = obj["dailyVolume"].toDouble();
    result.dailyVolatility = obj["dailyVolatility"].toDouble();
    result.avgImpact = obj["avgImpact"].toDouble();
    result.maxImpact = obj["maxImpact"].toDouble();
    result.confidence = obj["confidence"].toDouble();
    result.summary = obj["summary"].toString();
    
    QJsonObject fitObj = obj["impactFit"].toObject();
    result.impactFit.c = fitObj["c"].toDouble();
    result.impactFit.delta = fitObj["delta"].toDouble();
    result.impactFit.r_squared = fitObj["r_squared"].toDouble();
    result.impactFit.error_bar = fitObj["error_bar"].toDouble();
    
    QJsonArray metaArray = obj["metaOrders"].toArray();
    for (const auto& val : metaArray) {
        QJsonObject moObj = val.toObject();
        MetaOrder mo;
        mo.Q = moObj["Q"].toDouble();
        mo.epsilon = moObj["epsilon"].toInt();
        mo.delta_p = moObj["delta_p"].toDouble();
        mo.start_time = moObj["start_time"].toDouble();
        mo.end_time = moObj["end_time"].toDouble();
        result.metaOrders.append(mo);
    }
    
    return result;
}

