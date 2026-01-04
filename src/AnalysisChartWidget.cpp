#include "AnalysisChartWidget.h"
#include "SquareRootAnalysis.h"
#include "GravityModelAnalysis.h"
#include "PriceImpactAnalysis.h"
#include "CandlestickPatternAnalysis.h"
#include "TradingStrategies.h"
#include "MLPredictor.h"
#include "StockData.h"
#include <QPainter>
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <QMap>

AnalysisChartWidget::AnalysisChartWidget(QWidget *parent)
    : QWidget(parent)
    , chartType_("")
{
    setMinimumSize(400, 300);
    setBackgroundRole(QPalette::Base);
}

AnalysisChartWidget::~AnalysisChartWidget() {
}

void AnalysisChartWidget::clear() {
    chartType_ = "";
    dataPoints_.clear();
    title_ = "";
    xAxisLabel_ = "";
    yAxisLabel_ = "";
    pricePoints_.clear();
    buySignals_.clear();
    sellSignals_.clear();
    maFastPoints_.clear();
    maSlowPoints_.clear();
    historicalPoints_.clear();
    predictionPoints_.clear();
    historicalDataPoints_.clear();
    predictionDataPoints_.clear();

    // Clear technical indicators data
    klineData_.clear();
    indicatorLine1_.clear();
    indicatorLine2_.clear();
    indicatorLine3_.clear();
    indicatorLine4_.clear();
    upperBand_.clear();
    lowerBand_.clear();
    histogramData_.clear();
    indicatorName_.clear();

    update();
}

void AnalysisChartWidget::displaySquareRootAnalysis(const SquareRootAnalysisResult& result, const QVector<StockKLine>& klineData) {
    chartType_ = "square_root";
    title_ = "平方根分析 - 价格预测";
    xAxisLabel_ = "日期";
    yAxisLabel_ = "价格";
    
    dataPoints_.clear();
    historicalDataPoints_.clear();
    predictionDataPoints_.clear();
    
    // Add historical data points
    if (!klineData.isEmpty()) {
        chartStartDate_ = klineData.first().dateTime;
        for (int i = 0; i < klineData.size(); ++i) {
            double days = chartStartDate_.daysTo(klineData[i].dateTime);
            historicalDataPoints_.append(QPointF(days, klineData[i].close));
        }
    }
    
    // Add prediction points (future dates)
    if (!result.predictionPoints.isEmpty()) {
        if (chartStartDate_.isNull() && !klineData.isEmpty()) {
            chartStartDate_ = klineData.first().dateTime;
        } else if (chartStartDate_.isNull()) {
            chartStartDate_ = result.predictionPoints.first().dateTime;
        }
        
        for (const AnalysisPoint& point : result.predictionPoints) {
            double days = chartStartDate_.daysTo(point.dateTime);
            predictionDataPoints_.append(QPointF(days, point.predictedPrice));
        }
    }
    
    // Combine for display (historical + prediction)
    dataPoints_ = historicalDataPoints_;
    dataPoints_.append(predictionDataPoints_);
    
    update();
}

void AnalysisChartWidget::displayGravityModelAnalysis(const GravityModelAnalysisResult& result, const QVector<StockKLine>& klineData) {
    chartType_ = "gravity";
    title_ = "重力模型分析 - 价格预测";
    xAxisLabel_ = "日期";
    yAxisLabel_ = "价格";
    
    dataPoints_.clear();
    historicalDataPoints_.clear();
    predictionDataPoints_.clear();
    
    // Add historical data points
    if (!klineData.isEmpty()) {
        chartStartDate_ = klineData.first().dateTime;
        for (int i = 0; i < klineData.size(); ++i) {
            double days = chartStartDate_.daysTo(klineData[i].dateTime);
            historicalDataPoints_.append(QPointF(days, klineData[i].close));
        }
    }
    
    // Add prediction points (future dates)
    if (!result.predictionPoints.isEmpty()) {
        if (chartStartDate_.isNull() && !klineData.isEmpty()) {
            chartStartDate_ = klineData.first().dateTime;
        } else if (chartStartDate_.isNull()) {
            chartStartDate_ = result.predictionPoints.first().dateTime;
        }
        
        for (const GravityAnalysisPoint& point : result.predictionPoints) {
            double days = chartStartDate_.daysTo(point.dateTime);
            predictionDataPoints_.append(QPointF(days, point.predictedPrice));
        }
    }
    
    // Combine for display (historical + prediction)
    dataPoints_ = historicalDataPoints_;
    dataPoints_.append(predictionDataPoints_);
    
    update();
}

void AnalysisChartWidget::displayPriceImpactAnalysis(const PriceImpactAnalysisResult& result) {
    chartType_ = "price_impact";
    title_ = "价格影响分析 - 幂律拟合";
    xAxisLabel_ = "交易量 (Q)";
    yAxisLabel_ = "价格影响 (I)";
    
    dataPoints_.clear();
    // Display binned averages if available, or use metaorders
    // For simplicity, we'll create points from the power law fit
    if (result.impactFit.c > 0 && result.impactFit.delta > 0) {
        double minQ = 0.001;
        double maxQ = 1.0;
        int numPoints = 50;
        for (int i = 0; i < numPoints; ++i) {
            double Q = minQ + (maxQ - minQ) * i / (numPoints - 1);
            double I = result.impactFit.c * std::pow(Q, result.impactFit.delta);
            dataPoints_.append(QPointF(Q, I));
        }
    }
    
    update();
}

void AnalysisChartWidget::displayCandlestickPatternAnalysis(const CandlestickPatternAnalysisResult& result, const QVector<StockKLine>& klineData) {
    chartType_ = "candlestick";
    title_ = "K线模式分析 - 价格预测";
    xAxisLabel_ = "日期";
    yAxisLabel_ = "价格";
    
    dataPoints_.clear();
    historicalDataPoints_.clear();
    predictionDataPoints_.clear();
    
    // Add historical data points
    if (!klineData.isEmpty()) {
        chartStartDate_ = klineData.first().dateTime;
        for (int i = 0; i < klineData.size(); ++i) {
            double days = chartStartDate_.daysTo(klineData[i].dateTime);
            historicalDataPoints_.append(QPointF(days, klineData[i].close));
        }
    }
    
    // Add prediction points (future dates)
    if (!result.predictionPoints.isEmpty()) {
        if (chartStartDate_.isNull() && !klineData.isEmpty()) {
            chartStartDate_ = klineData.first().dateTime;
        } else if (chartStartDate_.isNull()) {
            chartStartDate_ = result.predictionPoints.first().dateTime;
        }
        
        for (const PatternPredictionPoint& point : result.predictionPoints) {
            double days = chartStartDate_.daysTo(point.dateTime);
            predictionDataPoints_.append(QPointF(days, point.predictedPrice));
        }
    }
    
    // Combine for display (historical + prediction)
    dataPoints_ = historicalDataPoints_;
    dataPoints_.append(predictionDataPoints_);
    
    update();
}

void AnalysisChartWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    // Fill background
    painter.fillRect(rect(), QColor(20, 20, 20));
    
    // Check if chart has data based on chart type
    bool hasData = false;
    if (chartType_ == "strategy") {
        hasData = !pricePoints_.isEmpty();
    } else if (chartType_ == "ml_prediction") {
        hasData = !historicalPoints_.isEmpty();
    } else if (chartType_.startsWith("indicator_")) {
        hasData = !klineData_.isEmpty();
    } else {
        hasData = !dataPoints_.isEmpty();
    }
    
    if (!hasData || chartType_.isEmpty()) {
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(rect(), Qt::AlignCenter, "暂无图表数据");
        return;
    }
    
    drawChart(painter);
}

void AnalysisChartWidget::drawChart(QPainter& painter) {
    if (chartType_ == "square_root") {
        drawSquareRootChart(painter);
    } else if (chartType_ == "gravity") {
        drawGravityChart(painter);
    } else if (chartType_ == "price_impact") {
        drawPriceImpactChart(painter);
    } else if (chartType_ == "candlestick") {
        drawCandlestickChart(painter);
    } else if (chartType_ == "indicator_sma") {
        drawSMAChart(painter);
    } else if (chartType_ == "indicator_ema") {
        drawEMAChart(painter);
    } else if (chartType_ == "indicator_rsi") {
        drawRSIChart(painter);
    } else if (chartType_ == "indicator_macd") {
        drawMACDChart(painter);
    } else if (chartType_ == "indicator_bollinger") {
        drawBollingerBandsChart(painter);
    } else if (chartType_ == "indicator_vwap") {
        drawVWAPChart(painter);
    } else if (chartType_ == "indicator_momentum") {
        drawMomentumChart(painter);
    } else if (chartType_ == "strategy") {
        drawStrategyChart(painter);
    } else if (chartType_ == "ml_prediction") {
        drawMLPredictionChart(painter);
    }
}

void AnalysisChartWidget::drawSquareRootChart(QPainter& painter) {
    QRectF chartArea(60, 40, width() - 100, height() - 80);
    
    // Combine historical and prediction points for range calculation
    QVector<QPointF> allPoints = historicalDataPoints_;
    allPoints.append(predictionDataPoints_);
    
    if (allPoints.isEmpty()) return;
    
    // Find min/max values from all points
    double minX = allPoints[0].x();
    double maxX = allPoints[0].x();
    double minY = allPoints[0].y();
    double maxY = allPoints[0].y();
    
    for (const QPointF& point : allPoints) {
        minX = qMin(minX, point.x());
        maxX = qMax(maxX, point.x());
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    
    // Add padding
    double xPadding = (maxX - minX) * 0.1;
    double yPadding = (maxY - minY) * 0.1;
    minX -= xPadding;
    maxX += xPadding;
    minY -= yPadding;
    maxY += yPadding;
    
    double xRange = maxX - minX;
    double yRange = maxY - minY;
    if (xRange == 0) xRange = 1;
    if (yRange == 0) yRange = 1;
    
    // Draw title with subtitle
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(QRectF(0, 5, width(), 20), Qt::AlignCenter, title_);
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.setPen(QColor(180, 180, 180));
    painter.drawText(QRectF(0, 22, width(), 15), Qt::AlignCenter, "基于平方根模型的价格预测趋势");
    
    // Draw grid
    painter.setPen(QPen(QColor(80, 80, 80), 1, Qt::DashLine));
    int gridLines = 5;
    for (int i = 0; i <= gridLines; ++i) {
        double x = chartArea.left() + (chartArea.width() * i / gridLines);
        double y = chartArea.top() + (chartArea.height() * i / gridLines);
        painter.drawLine(x, chartArea.top(), x, chartArea.bottom());
        painter.drawLine(chartArea.left(), y, chartArea.right(), y);
    }
    
    // Draw axes
    painter.setPen(QPen(QColor(200, 200, 200), 2));
    painter.drawLine(chartArea.left(), chartArea.bottom(), chartArea.right(), chartArea.bottom());
    painter.drawLine(chartArea.left(), chartArea.top(), chartArea.left(), chartArea.bottom());
    
    // Draw axis labels with values
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.setPen(QColor(180, 180, 180));
    
    // X-axis labels - show actual dates if available
    if (!chartStartDate_.isNull()) {
        for (int i = 0; i <= 5; ++i) {
            double x = chartArea.left() + (chartArea.width() * i / 5);
            double days = minX + (xRange * i / 5);
            QDateTime labelDate = chartStartDate_.addDays(static_cast<int>(days));
            QString label = labelDate.toString("MM/dd");
            painter.drawText(QRectF(x - 30, chartArea.bottom() + 5, 60, 15), Qt::AlignCenter, label);
        }
    } else {
        // Fallback to days if no start date
        for (int i = 0; i <= 5; ++i) {
            double x = chartArea.left() + (chartArea.width() * i / 5);
            double value = minX + (xRange * i / 5);
            QString label = QString::number(value, 'f', 0) + "天";
            painter.drawText(QRectF(x - 30, chartArea.bottom() + 5, 60, 15), Qt::AlignCenter, label);
        }
    }
    painter.drawText(QRectF(chartArea.left(), chartArea.bottom() + 20, chartArea.width(), 15), 
                     Qt::AlignCenter, xAxisLabel_);
    
    // Y-axis labels
    painter.save();
    painter.translate(15, chartArea.center().y());
    painter.rotate(-90);
    painter.drawText(QRectF(-100, 0, 200, 15), Qt::AlignCenter, yAxisLabel_);
    painter.restore();
    
    for (int i = 0; i <= 5; ++i) {
        double y = chartArea.bottom() - (chartArea.height() * i / 5);
        double value = minY + (yRange * i / 5);
        QString label = QString::number(value, 'f', 2);
        painter.drawText(QRectF(0, y - 8, chartArea.left() - 5, 16), Qt::AlignRight | Qt::AlignVCenter, label);
    }
    
    // Draw historical data line (solid, gray)
    if (!historicalDataPoints_.isEmpty()) {
        painter.setPen(QPen(QColor(150, 150, 150), 2));
        QPointF lastPoint;
        bool firstPoint = true;
        for (const QPointF& point : historicalDataPoints_) {
            double x = chartArea.left() + (point.x() - minX) / xRange * chartArea.width();
            double y = chartArea.bottom() - (point.y() - minY) / yRange * chartArea.height();
            QPointF chartPoint(x, y);
            
            if (!firstPoint) {
                painter.drawLine(lastPoint, chartPoint);
            }
            lastPoint = chartPoint;
            firstPoint = false;
        }
        
        // Draw vertical separator line between historical and prediction
        if (!predictionDataPoints_.isEmpty()) {
            double separatorX = chartArea.left() + (lastPoint.x() - minX) / xRange * chartArea.width();
            painter.setPen(QPen(QColor(200, 200, 200), 1, Qt::DashLine));
            painter.drawLine(separatorX, chartArea.top(), separatorX, chartArea.bottom());
        }
    }
    
    // Draw prediction data line (dashed, blue) with gradient fill
    if (!predictionDataPoints_.isEmpty()) {
        QLinearGradient gradient(chartArea.left(), chartArea.top(), chartArea.left(), chartArea.bottom());
        gradient.setColorAt(0, QColor(100, 150, 255, 200));
        gradient.setColorAt(1, QColor(100, 150, 255, 50));
        
        painter.setPen(QPen(QColor(100, 150, 255), 3, Qt::DashLine));
        painter.setBrush(QBrush(gradient));
        
        QPolygonF polygon;
        QPointF lastPoint;
        bool firstPoint = true;
        
        // Find the last historical point to connect with prediction
        if (!historicalDataPoints_.isEmpty()) {
            QPointF lastHistPoint = historicalDataPoints_.last();
            double x = chartArea.left() + (lastHistPoint.x() - minX) / xRange * chartArea.width();
            double y = chartArea.bottom() - (lastHistPoint.y() - minY) / yRange * chartArea.height();
            lastPoint = QPointF(x, y);
            polygon.append(lastPoint);
        }
        
        for (const QPointF& point : predictionDataPoints_) {
            double x = chartArea.left() + (point.x() - minX) / xRange * chartArea.width();
            double y = chartArea.bottom() - (point.y() - minY) / yRange * chartArea.height();
            QPointF chartPoint(x, y);
            
            if (!firstPoint) {
                painter.drawLine(lastPoint, chartPoint);
            }
            painter.setBrush(QBrush(QColor(100, 150, 255)));
            painter.drawEllipse(chartPoint, 4, 4);
            
            polygon.append(chartPoint);
            lastPoint = chartPoint;
            firstPoint = false;
        }
        
        // Draw area under prediction curve
        if (polygon.size() > 1) {
            polygon.append(QPointF(lastPoint.x(), chartArea.bottom()));
            if (!historicalDataPoints_.isEmpty()) {
                QPointF firstPredPoint = predictionDataPoints_.first();
                double x = chartArea.left() + (firstPredPoint.x() - minX) / xRange * chartArea.width();
                polygon.append(QPointF(x, chartArea.bottom()));
            } else {
                polygon.append(QPointF(polygon.first().x(), chartArea.bottom()));
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(QBrush(gradient));
            painter.drawPolygon(polygon);
        }
    }
    
    // Draw legend
    painter.setPen(QColor(200, 200, 200));
    painter.setFont(QFont("Microsoft YaHei", 8));
    int legendY = chartArea.top() + 5;
    int legendX = chartArea.right() - 150;
    
    if (!historicalDataPoints_.isEmpty()) {
        painter.setPen(QPen(QColor(150, 150, 150), 2));
        painter.drawLine(legendX, legendY, legendX + 20, legendY);
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "历史价格");
        legendY += 18;
    }
    
    if (!predictionDataPoints_.isEmpty()) {
        painter.setPen(QPen(QColor(100, 150, 255), 2, Qt::DashLine));
        painter.drawLine(legendX, legendY, legendX + 20, legendY);
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "预测价格");
    }
}

void AnalysisChartWidget::drawGravityChart(QPainter& painter) {
    drawSquareRootChart(painter);  // Similar structure
}

void AnalysisChartWidget::drawPriceImpactChart(QPainter& painter) {
    QRectF chartArea(50, 30, width() - 80, height() - 60);
    
    if (dataPoints_.isEmpty()) return;
    
    // Find min/max values
    double minX = dataPoints_[0].x();
    double maxX = dataPoints_[0].x();
    double minY = dataPoints_[0].y();
    double maxY = dataPoints_[0].y();
    
    for (const QPointF& point : dataPoints_) {
        minX = qMin(minX, point.x());
        maxX = qMax(maxX, point.x());
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    
    double xRange = maxX - minX;
    double yRange = maxY - minY;
    if (xRange == 0) xRange = 1;
    if (yRange == 0) yRange = 1;
    
    // Draw title
    painter.setPen(QColor(200, 200, 200));
    painter.drawText(QRectF(0, 0, width(), 25), Qt::AlignCenter, title_);
    
    // Draw axes
    painter.setPen(QColor(150, 150, 150));
    painter.drawLine(chartArea.left(), chartArea.bottom(), chartArea.right(), chartArea.bottom());
    painter.drawLine(chartArea.left(), chartArea.top(), chartArea.left(), chartArea.bottom());
    
    // Draw labels
    painter.drawText(QRectF(chartArea.left(), chartArea.bottom() + 5, chartArea.width(), 20), 
                     Qt::AlignCenter, xAxisLabel_);
    painter.save();
    painter.translate(10, chartArea.center().y());
    painter.rotate(-90);
    painter.drawText(QRectF(-100, 0, 200, 20), Qt::AlignCenter, yAxisLabel_);
    painter.restore();
    
    // Draw power law curve
    painter.setPen(QPen(QColor(255, 150, 100), 2));
    QPointF lastPoint;
    bool firstPoint = true;
    
    for (const QPointF& point : dataPoints_) {
        double x = chartArea.left() + (point.x() - minX) / xRange * chartArea.width();
        double y = chartArea.bottom() - (point.y() - minY) / yRange * chartArea.height();
        QPointF chartPoint(x, y);
        
        if (!firstPoint) {
            painter.drawLine(lastPoint, chartPoint);
        }
        
        lastPoint = chartPoint;
        firstPoint = false;
    }
}

void AnalysisChartWidget::drawCandlestickChart(QPainter& painter) {
    drawSquareRootChart(painter);  // Similar structure
}

void AnalysisChartWidget::displayStrategyChart(const StrategyResult& strategyResult, const QVector<StockKLine>& klineData, const QString& title) {
    chartType_ = "strategy";
    title_ = title;
    xAxisLabel_ = "日期";
    yAxisLabel_ = "价格";
    
    // Clear previous data
    pricePoints_.clear();
    buySignals_.clear();
    sellSignals_.clear();
    maFastPoints_.clear();
    maSlowPoints_.clear();
    
    if (klineData.isEmpty()) {
        update();
        return;
    }
    
    // Create price map for quick lookup
    QMap<QDate, int> dateToIndex;
    for (int i = 0; i < klineData.size(); ++i) {
        dateToIndex[klineData[i].dateTime.date()] = i;
    }
    
    // Add price points
    for (int i = 0; i < klineData.size(); ++i) {
        pricePoints_.append(QPointF(i, klineData[i].close));
    }
    
    // Add buy/sell signals
    for (const TradingSignal& signal : strategyResult.tradingSignals) {
        QDate signalDate = signal.date.date();
        if (dateToIndex.contains(signalDate)) {
            int index = dateToIndex[signalDate];
            if (signal.action == "buy") {
                buySignals_.append(QPointF(index, signal.price));
            } else if (signal.action == "sell") {
                sellSignals_.append(QPointF(index, signal.price));
            }
        }
    }
    
    // For trend following strategy, calculate and add MA lines
    if (strategyResult.strategyName.contains("趋势", Qt::CaseInsensitive) || 
        strategyResult.strategyName.contains("Trend", Qt::CaseInsensitive)) {
        // Calculate fast MA (50) and slow MA (200) - adjust if data is insufficient
        int fastPeriod = qMin(50, klineData.size() / 2);
        int slowPeriod = qMin(200, klineData.size() - 10);
        if (fastPeriod < 5) fastPeriod = 5;
        if (slowPeriod < 20) slowPeriod = 20;
        
        // Calculate fast MA
        for (int i = fastPeriod - 1; i < klineData.size(); ++i) {
            double sum = 0.0;
            for (int j = i - fastPeriod + 1; j <= i; ++j) {
                sum += klineData[j].close;
            }
            double ma = sum / fastPeriod;
            maFastPoints_.append(QPointF(i, ma));
        }
        
        // Calculate slow MA
        for (int i = slowPeriod - 1; i < klineData.size(); ++i) {
            double sum = 0.0;
            for (int j = i - slowPeriod + 1; j <= i; ++j) {
                sum += klineData[j].close;
            }
            double ma = sum / slowPeriod;
            maSlowPoints_.append(QPointF(i, ma));
        }
    }
    
    update();
}

void AnalysisChartWidget::displayMLPredictionChart(const QVector<MLPredictionResult>& predictions, const QVector<StockKLine>& klineData, const QString& title) {
    chartType_ = "ml_prediction";
    title_ = title;
    xAxisLabel_ = "日期";
    yAxisLabel_ = "价格";
    
    // Clear previous data
    historicalPoints_.clear();
    predictionPoints_.clear();
    
    if (klineData.isEmpty()) {
        update();
        return;
    }
    
    // Add historical price points
    for (int i = 0; i < klineData.size(); ++i) {
        historicalPoints_.append(QPointF(i, klineData[i].close));
    }
    
    // Add prediction points
    if (!predictions.isEmpty()) {
        int startX = klineData.size();
        for (int i = 0; i < predictions.size(); ++i) {
            predictionPoints_.append(QPointF(startX + i, predictions[i].predictedPrice));
        }
    }
    
    update();
}

void AnalysisChartWidget::drawStrategyChart(QPainter& painter) {
    QRectF chartArea(60, 40, width() - 100, height() - 80);
    
    if (pricePoints_.isEmpty()) {
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(rect(), Qt::AlignCenter, "暂无数据");
        return;
    }
    
    // Find min/max values
    double minX = 0;
    double maxX = pricePoints_.last().x();
    double minY = pricePoints_[0].y();
    double maxY = pricePoints_[0].y();
    
    for (const QPointF& point : pricePoints_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    
    // Include MA lines in range calculation
    for (const QPointF& point : maFastPoints_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    for (const QPointF& point : maSlowPoints_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    
    // Include signals in range
    for (const QPointF& point : buySignals_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    for (const QPointF& point : sellSignals_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    
    // Add padding
    double yPadding = (maxY - minY) * 0.1;
    minY -= yPadding;
    maxY += yPadding;
    
    double yRange = maxY - minY;
    if (yRange == 0) yRange = 1;
    
    // Draw title
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(QRectF(0, 5, width(), 20), Qt::AlignCenter, title_);
    
    // Draw grid and axes
    drawGrid(painter, chartArea.toRect(), minX, maxX, minY, maxY);
    drawAxes(painter, chartArea.toRect(), minX, maxX, minY, maxY);
    
    // Draw slow MA line (if available)
    if (!maSlowPoints_.isEmpty()) {
        painter.setPen(QPen(QColor(255, 200, 100), 2));
        QPointF lastPoint;
        bool firstPoint = true;
        for (const QPointF& point : maSlowPoints_) {
            QPointF chartPoint = mapToChart(point, chartArea.toRect(), minX, maxX, minY, maxY);
            if (!firstPoint) {
                painter.drawLine(lastPoint, chartPoint);
            }
            lastPoint = chartPoint;
            firstPoint = false;
        }
    }
    
    // Draw fast MA line (if available)
    if (!maFastPoints_.isEmpty()) {
        painter.setPen(QPen(QColor(100, 200, 255), 2));
        QPointF lastPoint;
        bool firstPoint = true;
        for (const QPointF& point : maFastPoints_) {
            QPointF chartPoint = mapToChart(point, chartArea.toRect(), minX, maxX, minY, maxY);
            if (!firstPoint) {
                painter.drawLine(lastPoint, chartPoint);
            }
            lastPoint = chartPoint;
            firstPoint = false;
        }
    }
    
    // Draw price line
    painter.setPen(QPen(QColor(200, 200, 200), 2));
    QPointF lastPoint;
    bool firstPoint = true;
    for (const QPointF& point : pricePoints_) {
        QPointF chartPoint = mapToChart(point, chartArea.toRect(), minX, maxX, minY, maxY);
        if (!firstPoint) {
            painter.drawLine(lastPoint, chartPoint);
        }
        lastPoint = chartPoint;
        firstPoint = false;
    }
    
    // Draw buy signals (green upward arrows)
    painter.setPen(QPen(QColor(0, 255, 0), 2));
    painter.setBrush(QBrush(QColor(0, 255, 0)));
    for (const QPointF& signal : buySignals_) {
        QPointF chartPoint = mapToChart(signal, chartArea.toRect(), minX, maxX, minY, maxY);
        // Draw upward arrow
        QPolygonF arrow;
        arrow << QPointF(chartPoint.x(), chartPoint.y() - 10)
              << QPointF(chartPoint.x() - 5, chartPoint.y() - 5)
              << QPointF(chartPoint.x() + 5, chartPoint.y() - 5);
        painter.drawPolygon(arrow);
        painter.drawEllipse(chartPoint, 4, 4);
    }
    
    // Draw sell signals (red downward arrows)
    painter.setPen(QPen(QColor(255, 0, 0), 2));
    painter.setBrush(QBrush(QColor(255, 0, 0)));
    for (const QPointF& signal : sellSignals_) {
        QPointF chartPoint = mapToChart(signal, chartArea.toRect(), minX, maxX, minY, maxY);
        // Draw downward arrow
        QPolygonF arrow;
        arrow << QPointF(chartPoint.x(), chartPoint.y() + 10)
              << QPointF(chartPoint.x() - 5, chartPoint.y() + 5)
              << QPointF(chartPoint.x() + 5, chartPoint.y() + 5);
        painter.drawPolygon(arrow);
        painter.drawEllipse(chartPoint, 4, 4);
    }
    
    // Draw legend
    painter.setFont(QFont("Microsoft YaHei", 8));
    int legendY = chartArea.top() + 5;
    int legendX = chartArea.right() - 150;
    
    painter.setPen(QColor(200, 200, 200));
    painter.drawLine(legendX, legendY, legendX + 20, legendY);
    painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "价格");
    
    if (!maFastPoints_.isEmpty()) {
        legendY += 18;
        painter.setPen(QPen(QColor(100, 200, 255), 2));
        painter.drawLine(legendX, legendY, legendX + 20, legendY);
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "快线MA");
    }
    
    if (!maSlowPoints_.isEmpty()) {
        legendY += 18;
        painter.setPen(QPen(QColor(255, 200, 100), 2));
        painter.drawLine(legendX, legendY, legendX + 20, legendY);
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "慢线MA");
    }
    
    legendY += 18;
    painter.setPen(QPen(QColor(0, 255, 0), 2));
    painter.setBrush(QBrush(QColor(0, 255, 0)));
    painter.drawEllipse(legendX + 8, legendY - 4, 8, 8);
    painter.setPen(QColor(200, 200, 200));
    painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "买入信号");
    
    legendY += 18;
    painter.setPen(QPen(QColor(255, 0, 0), 2));
    painter.setBrush(QBrush(QColor(255, 0, 0)));
    painter.drawEllipse(legendX + 8, legendY - 4, 8, 8);
    painter.setPen(QColor(200, 200, 200));
    painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "卖出信号");

    // Draw strategy statistics
    painter.setFont(QFont("Microsoft YaHei", 9));
    painter.setPen(QColor(255, 255, 255));
    int statsX = 10;
    int statsY = chartArea.bottom() + 20;

    painter.drawText(statsX, statsY, "策略统计:");
    statsY += 15;

    painter.setPen(QColor(0, 255, 0));
    painter.drawText(statsX, statsY, QString("买入信号: %1").arg(buySignals_.size()));
    statsY += 12;

    painter.setPen(QColor(255, 0, 0));
    painter.drawText(statsX, statsY, QString("卖出信号: %1").arg(sellSignals_.size()));
    statsY += 15;

    // Strategy type information
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));

    if (!maFastPoints_.isEmpty() && !maSlowPoints_.isEmpty()) {
        painter.drawText(statsX, statsY, "趋势跟随策略:");
        statsY += 12;
        painter.drawText(statsX + 10, statsY, "快慢均线交叉产生交易信号");
    } else {
        painter.drawText(statsX, statsY, "移动平均策略");
        statsY += 12;
        painter.drawText(statsX + 10, statsY, "基于价格趋势的交易信号");
    }
}

void AnalysisChartWidget::drawMLPredictionChart(QPainter& painter) {
    QRectF chartArea(60, 40, width() - 100, height() - 80);
    
    if (historicalPoints_.isEmpty()) {
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(rect(), Qt::AlignCenter, "暂无数据");
        return;
    }
    
    // Find min/max values
    double minX = 0;
    double maxX = historicalPoints_.last().x();
    double minY = historicalPoints_[0].y();
    double maxY = historicalPoints_[0].y();
    
    for (const QPointF& point : historicalPoints_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    
    if (!predictionPoints_.isEmpty()) {
        maxX = predictionPoints_.last().x();
        for (const QPointF& point : predictionPoints_) {
            minY = qMin(minY, point.y());
            maxY = qMax(maxY, point.y());
        }
    }
    
    // Add padding
    double yPadding = (maxY - minY) * 0.1;
    minY -= yPadding;
    maxY += yPadding;
    
    double yRange = maxY - minY;
    if (yRange == 0) yRange = 1;
    
    // Draw title
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(QRectF(0, 5, width(), 20), Qt::AlignCenter, title_);
    
    // Draw grid and axes
    drawGrid(painter, chartArea.toRect(), minX, maxX, minY, maxY);
    drawAxes(painter, chartArea.toRect(), minX, maxX, minY, maxY);
    
    // Draw historical price line
    painter.setPen(QPen(QColor(200, 200, 200), 2));
    QPointF lastPoint;
    bool firstPoint = true;
    for (const QPointF& point : historicalPoints_) {
        QPointF chartPoint = mapToChart(point, chartArea.toRect(), minX, maxX, minY, maxY);
        if (!firstPoint) {
            painter.drawLine(lastPoint, chartPoint);
        }
        lastPoint = chartPoint;
        firstPoint = false;
    }
    
    // Draw vertical separator between historical and prediction
    if (!predictionPoints_.isEmpty()) {
        QPointF separatorPoint = mapToChart(QPointF(historicalPoints_.last().x(), (minY + maxY) / 2), 
                                            chartArea.toRect(), minX, maxX, minY, maxY);
        painter.setPen(QPen(QColor(150, 150, 150), 1, Qt::DashLine));
        painter.drawLine(separatorPoint.x(), chartArea.top(), separatorPoint.x(), chartArea.bottom());
        
        // Draw prediction line (dashed)
        painter.setPen(QPen(QColor(255, 150, 100), 2, Qt::DashLine));
        QPointF predictionStart = mapToChart(QPointF(historicalPoints_.last().x(), historicalPoints_.last().y()),
                                             chartArea.toRect(), minX, maxX, minY, maxY);
        lastPoint = predictionStart;
        firstPoint = true;
        
        for (const QPointF& point : predictionPoints_) {
            QPointF chartPoint = mapToChart(point, chartArea.toRect(), minX, maxX, minY, maxY);
            if (!firstPoint) {
                painter.drawLine(lastPoint, chartPoint);
            }
            painter.setBrush(QBrush(QColor(255, 150, 100)));
            painter.drawEllipse(chartPoint, 3, 3);
            lastPoint = chartPoint;
            firstPoint = false;
        }
    }
    
    // Draw legend
    painter.setFont(QFont("Microsoft YaHei", 8));
    int legendY = chartArea.top() + 5;
    int legendX = chartArea.right() - 150;
    
    painter.setPen(QColor(200, 200, 200));
    painter.drawLine(legendX, legendY, legendX + 20, legendY);
    painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "历史价格");
    
    if (!predictionPoints_.isEmpty()) {
        legendY += 18;
        painter.setPen(QPen(QColor(255, 150, 100), 2, Qt::DashLine));
        painter.drawLine(legendX, legendY, legendX + 20, legendY);
        painter.setPen(QColor(200, 200, 200));
        painter.drawText(QRectF(legendX + 25, legendY - 8, 100, 16), "预测价格");
    }

    // Draw prediction statistics
    painter.setFont(QFont("Microsoft YaHei", 9));
    painter.setPen(QColor(255, 255, 255));
    int statsX = 10;
    int statsY = chartArea.bottom() + 20;

    painter.drawText(statsX, statsY, "预测统计:");
    statsY += 15;

    painter.setPen(QColor(200, 200, 200));
    painter.drawText(statsX, statsY, QString("历史数据点: %1").arg(historicalPoints_.size()));
    statsY += 12;

    if (!predictionPoints_.isEmpty()) {
        painter.drawText(statsX, statsY, QString("预测数据点: %1").arg(predictionPoints_.size()));
        statsY += 15;

        // Calculate prediction trend
        if (predictionPoints_.size() >= 2) {
            double firstPred = predictionPoints_.first().y();
            double lastPred = predictionPoints_.last().y();
            double change = ((lastPred - firstPred) / firstPred) * 100;

            QString trend = change > 0 ? "上涨预测" : "下跌预测";
            QColor trendColor = change > 0 ? QColor(0, 255, 0) : QColor(255, 0, 0);
            painter.setPen(trendColor);
            painter.drawText(statsX, statsY, QString("预测趋势: %1 (%.2f%)").arg(trend).arg(change));
        }
    }

    // Model explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    statsY += 15;
    painter.drawText(statsX, statsY, "机器学习预测:");
    statsY += 12;
    painter.drawText(statsX + 10, statsY, "基于历史价格数据训练模型");
    statsY += 12;
    painter.drawText(statsX + 10, statsY, "预测未来价格走势和趋势");
}

void AnalysisChartWidget::drawAxes(QPainter& painter, const QRect& chartRect, double minX, double maxX, double minY, double maxY) {
    painter.setPen(QPen(QColor(200, 200, 200), 2));
    painter.drawLine(chartRect.left(), chartRect.bottom(), chartRect.right(), chartRect.bottom());
    painter.drawLine(chartRect.left(), chartRect.top(), chartRect.left(), chartRect.bottom());
    
    // Draw axis labels
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.setPen(QColor(180, 180, 180));
    
    // X-axis labels
    int numLabels = 5;
    for (int i = 0; i <= numLabels; ++i) {
        double x = chartRect.left() + (chartRect.width() * i / numLabels);
        double value = minX + (maxX - minX) * i / numLabels;
        QString label = QString::number(value, 'f', 0);
        painter.drawText(QRectF(x - 30, chartRect.bottom() + 5, 60, 15), Qt::AlignCenter, label);
    }
    painter.drawText(QRectF(chartRect.left(), chartRect.bottom() + 20, chartRect.width(), 15), 
                     Qt::AlignCenter, xAxisLabel_);
    
    // Y-axis labels
    painter.save();
    painter.translate(15, chartRect.center().y());
    painter.rotate(-90);
    painter.drawText(QRectF(-100, 0, 200, 15), Qt::AlignCenter, yAxisLabel_);
    painter.restore();
    
    for (int i = 0; i <= numLabels; ++i) {
        double y = chartRect.bottom() - (chartRect.height() * i / numLabels);
        double value = minY + (maxY - minY) * i / numLabels;
        QString label = QString::number(value, 'f', 2);
        painter.drawText(QRectF(0, y - 8, chartRect.left() - 5, 16), Qt::AlignRight | Qt::AlignVCenter, label);
    }
}

void AnalysisChartWidget::drawGrid(QPainter& painter, const QRect& chartRect, double /*minX*/, double /*maxX*/, double /*minY*/, double /*maxY*/) {
    painter.setPen(QPen(QColor(80, 80, 80), 1, Qt::DashLine));
    int gridLines = 5;
    for (int i = 0; i <= gridLines; ++i) {
        double x = chartRect.left() + (chartRect.width() * i / gridLines);
        double y = chartRect.top() + (chartRect.height() * i / gridLines);
        painter.drawLine(x, chartRect.top(), x, chartRect.bottom());
        painter.drawLine(chartRect.left(), y, chartRect.right(), y);
    }
}

QPointF AnalysisChartWidget::mapToChart(const QPointF& point, const QRect& chartRect, double minX, double maxX, double minY, double maxY) {
    double xRange = maxX - minX;
    double yRange = maxY - minY;
    if (xRange == 0) xRange = 1;
    if (yRange == 0) yRange = 1;
    
    double x = chartRect.left() + (point.x() - minX) / xRange * chartRect.width();
    double y = chartRect.bottom() - (point.y() - minY) / yRange * chartRect.height();
    return QPointF(x, y);
}

AnalysisResultWidget::AnalysisResultWidget(const QString& algorithmName, QWidget *parent)
    : QWidget(parent)
    , algorithmName_(algorithmName)
{
    layout_ = new QHBoxLayout(this);
    layout_->setContentsMargins(2, 2, 2, 2);  // 紧凑的边距
    layout_->setSpacing(2);
    
    // Create horizontal splitter for text and chart (left-right split)
    contentSplitter_ = new QSplitter(Qt::Horizontal, this);
    contentSplitter_->setChildrenCollapsible(false);
    contentSplitter_->setHandleWidth(2);  // 更细的分隔条
    
    // Text edit - left side
    textEdit_ = new QTextEdit;
    textEdit_->setReadOnly(true);
    textEdit_->setPlaceholderText(QString("分析结果将显示在这里..."));
    textEdit_->setFont(QFont("Microsoft YaHei", 9));  // 更小的字体
    contentSplitter_->addWidget(textEdit_);
    
    // Chart widget - right side
    chartWidget_ = new AnalysisChartWidget;
    contentSplitter_->addWidget(chartWidget_);
    
    // Set splitter proportions: text 50%, chart 50%
    contentSplitter_->setStretchFactor(0, 1);  // Text (50%)
    contentSplitter_->setStretchFactor(1, 1);  // Chart (50%)
    
    layout_->addWidget(contentSplitter_);
}

AnalysisResultWidget::~AnalysisResultWidget() {
}

void AnalysisResultWidget::setTextContent(const QString& text) {
    // 检查是否为HTML格式（包含<html>标签）
    if (text.contains("<html>", Qt::CaseInsensitive)) {
        textEdit_->setHtml(text);
    } else {
        textEdit_->setPlainText(text);
    }
}

void AnalysisResultWidget::setChartData(const QString& chartType, const QVariant& data) {
    Q_UNUSED(chartType)
    Q_UNUSED(data)
    // Chart data will be set through specific display methods
}

void AnalysisResultWidget::clear() {
    textEdit_->clear();
    chartWidget_->clear();
}

AnalysisChartWidget* AnalysisResultWidget::getChartWidget() {
    return chartWidget_;
}

// Technical Indicators Chart Display Methods
void AnalysisChartWidget::displaySMAChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& sma5, const QVector<QPointF>& sma20, const QVector<QPointF>& sma50, const QVector<QPointF>& sma200) {
    chartType_ = "indicator_sma";
    indicatorName_ = "SMA";
    title_ = "简单移动平均线 (SMA)";

    klineData_ = klineData;
    indicatorLine1_ = sma5;    // SMA5
    indicatorLine2_ = sma20;   // SMA20
    indicatorLine3_ = sma50;   // SMA50
    indicatorLine4_ = sma200;  // SMA200

    update();
}

void AnalysisChartWidget::displayEMAChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& ema12, const QVector<QPointF>& ema26, const QVector<QPointF>& ema50) {
    chartType_ = "indicator_ema";
    indicatorName_ = "EMA";
    title_ = "指数移动平均线 (EMA)";

    klineData_ = klineData;
    indicatorLine1_ = ema12;   // EMA12
    indicatorLine2_ = ema26;   // EMA26
    indicatorLine3_ = ema50;   // EMA50

    update();
}

void AnalysisChartWidget::displayRSIChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& rsiValues) {
    chartType_ = "indicator_rsi";
    indicatorName_ = "RSI";
    title_ = "相对强弱指数 (RSI)";

    klineData_ = klineData;
    indicatorLine1_ = rsiValues;

    update();
}

void AnalysisChartWidget::displayMACDChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& macdLine, const QVector<QPointF>& signalLine, const QVector<QPointF>& histogram) {
    chartType_ = "indicator_macd";
    indicatorName_ = "MACD";
    title_ = "MACD 移动平均收敛散度";

    klineData_ = klineData;
    indicatorLine1_ = macdLine;     // MACD line
    indicatorLine2_ = signalLine;   // Signal line
    histogramData_ = histogram;   // Histogram

    update();
}

void AnalysisChartWidget::displayBollingerBandsChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& upperBand, const QVector<QPointF>& middleBand, const QVector<QPointF>& lowerBand) {
    chartType_ = "indicator_bollinger";
    indicatorName_ = "布林带";
    title_ = "布林带 (Bollinger Bands)";

    klineData_ = klineData;
    upperBand_ = upperBand;
    indicatorLine1_ = middleBand;  // Middle band (SMA)
    lowerBand_ = lowerBand;

    update();
}

void AnalysisChartWidget::displayVWAPChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& vwapValues) {
    chartType_ = "indicator_vwap";
    indicatorName_ = "VWAP";
    title_ = "成交量加权平均价格 (VWAP)";

    klineData_ = klineData;
    indicatorLine1_ = vwapValues;

    update();
}

void AnalysisChartWidget::displayMomentumChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& momentumValues) {
    chartType_ = "indicator_momentum";
    indicatorName_ = "动量";
    title_ = "动量指标 (Momentum)";

    klineData_ = klineData;
    indicatorLine1_ = momentumValues;

    update();
}

// Technical Indicators Chart Drawing Methods
void AnalysisChartWidget::drawSMAChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Create multi-panel layout: main chart (K-line + MAs) + volume
    int mainChartHeight = height() * 0.75;
    int volumeChartHeight = height() * 0.25;

    QRect mainChartRect(60, 20, width() - 80, mainChartHeight - 40);
    QRect volumeChartRect(60, mainChartHeight + 10, width() - 80, volumeChartHeight - 30);

    // Draw main chart with K-lines and SMAs
    drawCandlestickWithOverlays(painter, mainChartRect, true);

    // Draw volume bars
    drawVolumeBars(painter, volumeChartRect);

    // Draw title and statistics
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw SMA statistics panel
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "SMA 统计信息:");
    statsY += 15;

    if (!indicatorLine1_.isEmpty()) {
        double latestSMA5 = indicatorLine1_.last().y();
        double currentPrice = klineData_.last().close;
        QString trend = currentPrice > latestSMA5 ? "↗ 上涨" : "↘ 下跌";
        painter.setPen(QColor(255, 255, 0));
        painter.drawText(10, statsY, QString("SMA5: %.2f %1").arg(latestSMA5).arg(trend));
        statsY += 12;
    }

    if (!indicatorLine2_.isEmpty()) {
        double latestSMA20 = indicatorLine2_.last().y();
        painter.setPen(QColor(0, 255, 255));
        painter.drawText(10, statsY, QString("SMA20: %.2f").arg(latestSMA20));
        statsY += 12;
    }

    if (!indicatorLine3_.isEmpty()) {
        double latestSMA50 = indicatorLine3_.last().y();
        painter.setPen(QColor(255, 128, 0));
        painter.drawText(10, statsY, QString("SMA50: %.2f").arg(latestSMA50));
        statsY += 12;
    }

    if (!indicatorLine4_.isEmpty()) {
        double latestSMA200 = indicatorLine4_.last().y();
        painter.setPen(QColor(128, 128, 255));
        painter.drawText(10, statsY, QString("SMA200: %.2f").arg(latestSMA200));
        statsY += 15;
    }

    // Draw explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "说明: SMA反映价格平均趋势，周期越长越平滑");
    statsY += 12;
    painter.drawText(10, statsY, "信号: 价格突破SMA线产生交易信号");
}

void AnalysisChartWidget::drawEMAChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Similar to SMA chart but with EMA lines
    int mainChartHeight = height() * 0.75;
    int volumeChartHeight = height() * 0.25;

    QRect mainChartRect(60, 20, width() - 80, mainChartHeight - 40);
    QRect volumeChartRect(60, mainChartHeight + 10, width() - 80, volumeChartHeight - 30);

    // Draw main chart with K-lines and EMAs
    drawCandlestickWithOverlays(painter, mainChartRect, false);

    // Draw volume bars
    drawVolumeBars(painter, volumeChartRect);

    // Draw title and statistics
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw EMA statistics panel
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "EMA 统计信息:");
    statsY += 15;

    if (!indicatorLine1_.isEmpty()) {
        double latestEMA12 = indicatorLine1_.last().y();
        painter.setPen(QColor(255, 255, 0));
        painter.drawText(10, statsY, QString("EMA12: %.2f").arg(latestEMA12));
        statsY += 12;
    }

    if (!indicatorLine2_.isEmpty()) {
        double latestEMA26 = indicatorLine2_.last().y();
        painter.setPen(QColor(0, 255, 255));
        painter.drawText(10, statsY, QString("EMA26: %.2f").arg(latestEMA26));
        statsY += 12;
    }

    if (!indicatorLine3_.isEmpty()) {
        double latestEMA50 = indicatorLine3_.last().y();
        painter.setPen(QColor(255, 128, 0));
        painter.drawText(10, statsY, QString("EMA50: %.2f").arg(latestEMA50));
        statsY += 15;
    }

    // Draw explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "说明: EMA对近期价格更敏感，反应更快");
    statsY += 12;
    painter.drawText(10, statsY, "信号: EMA交叉常用于趋势确认和交易信号");
}

void AnalysisChartWidget::drawRSIChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Two-panel layout: main K-line + RSI oscillator
    int mainChartHeight = height() * 0.6;
    int rsiChartHeight = height() * 0.4;

    QRect mainChartRect(60, 20, width() - 80, mainChartHeight - 30);
    QRect rsiChartRect(60, mainChartHeight + 10, width() - 80, rsiChartHeight - 30);

    // Draw main K-line chart
    drawCandlestickChartOnly(painter, mainChartRect);

    // Draw RSI oscillator chart
    drawOscillatorChart(painter, rsiChartRect, indicatorLine1_, "RSI", 0, 100, QColor(255, 128, 0));

    // Draw title and RSI information
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw RSI statistics and signals
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "RSI 分析:");
    statsY += 15;

    if (!indicatorLine1_.isEmpty()) {
        double latestRSI = indicatorLine1_.last().y();
        QString rsiStatus;
        QColor statusColor;

        if (latestRSI > 70) {
            rsiStatus = "超买区 (卖出信号)";
            statusColor = QColor(255, 100, 100);
        } else if (latestRSI < 30) {
            rsiStatus = "超卖区 (买入信号)";
            statusColor = QColor(100, 255, 100);
        } else {
            rsiStatus = "中性区 (观望)";
            statusColor = QColor(255, 255, 100);
        }

        painter.setPen(statusColor);
        painter.drawText(10, statsY, QString("当前RSI: %.2f - %1").arg(latestRSI).arg(rsiStatus));
        statsY += 15;
    }

    // Draw signal levels
    painter.setPen(QColor(255, 100, 100));
    painter.drawText(10, statsY, "超买线: 70 (卖出)");
    statsY += 12;
    painter.setPen(QColor(100, 255, 100));
    painter.drawText(10, statsY, "超卖线: 30 (买入)");
    statsY += 12;
    painter.setPen(QColor(255, 255, 100));
    painter.drawText(10, statsY, "中性区: 30-70 (观望)");
    statsY += 15;

    // Draw explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "说明: RSI反映价格变动的速度和幅度");
    statsY += 12;
    painter.drawText(10, statsY, "应用: 超买超卖判断，背离信号识别");
}

void AnalysisChartWidget::drawMACDChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Three-panel layout: main K-line + MACD + Volume
    int mainChartHeight = height() * 0.5;
    int macdChartHeight = height() * 0.3;
    int volumeChartHeight = height() * 0.2;

    QRect mainChartRect(60, 20, width() - 80, mainChartHeight - 30);
    QRect macdChartRect(60, mainChartHeight + 10, width() - 80, macdChartHeight - 20);
    QRect volumeChartRect(60, mainChartHeight + macdChartHeight + 10, width() - 80, volumeChartHeight - 20);

    // Draw main K-line chart
    drawCandlestickChartOnly(painter, mainChartRect);

    // Draw MACD histogram and lines
    drawMACDHistogramChart(painter, macdChartRect);

    // Draw volume bars
    drawVolumeBars(painter, volumeChartRect);

    // Draw title and MACD information
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw MACD statistics
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "MACD 分析:");
    statsY += 15;

    if (!indicatorLine1_.isEmpty()) {
        double latestMACD = indicatorLine1_.last().y();
        painter.setPen(QColor(255, 255, 0));
        painter.drawText(10, statsY, QString("MACD线: %.4f").arg(latestMACD));
        statsY += 12;
    }

    if (!indicatorLine2_.isEmpty()) {
        double latestSignal = indicatorLine2_.last().y();
        painter.setPen(QColor(255, 0, 255));
        painter.drawText(10, statsY, QString("信号线: %.4f").arg(latestSignal));
        statsY += 12;
    }

    if (!histogramData_.isEmpty()) {
        double latestHist = histogramData_.last().y();
        QString histStatus = latestHist > 0 ? "多头" : "空头";
        QColor histColor = latestHist > 0 ? QColor(0, 255, 0) : QColor(255, 0, 0);
        painter.setPen(histColor);
        painter.drawText(10, statsY, QString("柱状图: %.4f (%1)").arg(latestHist).arg(histStatus));
        statsY += 15;
    }

    // Draw signal explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "信号:");
    statsY += 12;
    painter.setPen(QColor(0, 255, 0));
    painter.drawText(20, statsY, "金叉: MACD上穿信号线 → 买入");
    statsY += 12;
    painter.setPen(QColor(255, 0, 0));
    painter.drawText(20, statsY, "死叉: MACD下穿信号线 → 卖出");
    statsY += 12;
    painter.setPen(QColor(180, 180, 180));
    painter.drawText(20, statsY, "柱状图: 动能强弱指示");
}

void AnalysisChartWidget::drawBollingerBandsChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Main chart with K-lines and Bollinger Bands
    QRect chartRect(60, 40, width() - 80, height() - 80);

    // Draw Bollinger Bands (background fill)
    drawBollingerBandsFill(painter, chartRect);

    // Draw K-lines
    drawCandlestickOverlay(painter, chartRect);

    // Draw band lines
    drawIndicatorLines(painter, chartRect, {upperBand_, indicatorLine1_, lowerBand_},
                      {QColor(255, 0, 255), QColor(255, 255, 0), QColor(0, 255, 255)},
                      {"上轨", "中轨", "下轨"});

    // Draw title and Bollinger Bands information
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw Bollinger Bands statistics
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "布林带 分析:");
    statsY += 15;

    if (!upperBand_.isEmpty()) {
        double latestUpper = upperBand_.last().y();
        painter.setPen(QColor(255, 0, 255));
        painter.drawText(10, statsY, QString("上轨: %.2f (阻力)").arg(latestUpper));
        statsY += 12;
    }

    if (!indicatorLine1_.isEmpty()) {
        double latestMiddle = indicatorLine1_.last().y();
        painter.setPen(QColor(255, 255, 0));
        painter.drawText(10, statsY, QString("中轨: %.2f (趋势)").arg(latestMiddle));
        statsY += 12;
    }

    if (!lowerBand_.isEmpty()) {
        double latestLower = lowerBand_.last().y();
        painter.setPen(QColor(0, 255, 255));
        painter.drawText(10, statsY, QString("下轨: %.2f (支撑)").arg(latestLower));
        statsY += 15;
    }

    // Calculate band width
    if (!upperBand_.isEmpty() && !lowerBand_.isEmpty() && !indicatorLine1_.isEmpty()) {
        double upper = upperBand_.last().y();
        double lower = lowerBand_.last().y();
        double middle = indicatorLine1_.last().y();
        double bandwidth = (upper - lower) / middle * 100;

        QString volatility;
        QColor volColor;
        if (bandwidth > 15) {
            volatility = "高波动";
            volColor = QColor(255, 100, 100);
        } else if (bandwidth < 5) {
            volatility = "低波动";
            volColor = QColor(100, 255, 100);
        } else {
            volatility = "中等波动";
            volColor = QColor(255, 255, 100);
        }

        painter.setPen(volColor);
        painter.drawText(10, statsY, QString("带宽: %.2f%% (%1)").arg(bandwidth).arg(volatility));
        statsY += 15;
    }

    // Draw signal explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "信号:");
    statsY += 12;
    painter.setPen(QColor(255, 100, 100));
    painter.drawText(20, statsY, "触及上轨: 可能超买，反转风险");
    statsY += 12;
    painter.setPen(QColor(100, 255, 100));
    painter.drawText(20, statsY, "触及下轨: 可能超卖，反弹机会");
    statsY += 12;
    painter.setPen(QColor(255, 255, 100));
    painter.drawText(20, statsY, "带宽收缩: 突破前兆");
}

void AnalysisChartWidget::drawVWAPChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Main chart with K-lines and VWAP line
    QRect chartRect(60, 40, width() - 80, height() - 80);

    // Draw K-lines
    drawCandlestickChartOnly(painter, chartRect);

    // Draw VWAP line
    drawIndicatorLines(painter, chartRect, {indicatorLine1_}, {QColor(0, 255, 0)}, {"VWAP"});

    // Draw title and VWAP information
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw VWAP statistics
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "VWAP 分析:");
    statsY += 15;

    if (!indicatorLine1_.isEmpty()) {
        double latestVWAP = indicatorLine1_.last().y();
        double currentPrice = klineData_.last().close;
        QString position = currentPrice > latestVWAP ? "高于VWAP" : "低于VWAP";
        QColor posColor = currentPrice > latestVWAP ? QColor(0, 255, 0) : QColor(255, 0, 0);

        painter.setPen(QColor(0, 255, 0));
        painter.drawText(10, statsY, QString("VWAP: %.2f").arg(latestVWAP));
        statsY += 12;

        painter.setPen(posColor);
        painter.drawText(10, statsY, QString("当前价格: %.2f (%1)").arg(currentPrice).arg(position));
        statsY += 15;
    }

    // Draw explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "说明: VWAP反映成交量加权的平均价格");
    statsY += 12;
    painter.drawText(10, statsY, "信号:");
    statsY += 12;
    painter.setPen(QColor(0, 255, 0));
    painter.drawText(20, statsY, "价格 > VWAP: 多头趋势，买入信号");
    statsY += 12;
    painter.setPen(QColor(255, 0, 0));
    painter.drawText(20, statsY, "价格 < VWAP: 空头趋势，卖出信号");
}

void AnalysisChartWidget::drawMomentumChart(QPainter& painter) {
    if (klineData_.isEmpty()) return;

    // Two-panel layout: main K-line + Momentum oscillator
    int mainChartHeight = height() * 0.6;
    int momentumChartHeight = height() * 0.4;

    QRect mainChartRect(60, 20, width() - 80, mainChartHeight - 30);
    QRect momentumChartRect(60, mainChartHeight + 10, width() - 80, momentumChartHeight - 30);

    // Draw main K-line chart
    drawCandlestickChartOnly(painter, mainChartRect);

    // Draw Momentum oscillator chart
    drawOscillatorChart(painter, momentumChartRect, indicatorLine1_, "Momentum", -100, 100, QColor(255, 0, 255));

    // Draw title and Momentum information
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 12, QFont::Bold));
    painter.drawText(10, 15, title_);

    // Draw Momentum statistics
    painter.setFont(QFont("Microsoft YaHei", 9));
    int statsY = 35;
    painter.drawText(10, statsY, "动量指标分析:");
    statsY += 15;

    if (!indicatorLine1_.isEmpty()) {
        double latestMomentum = indicatorLine1_.last().y();
        QString direction = latestMomentum > 0 ? "上涨动量" : "下跌动量";
        QColor dirColor = latestMomentum > 0 ? QColor(0, 255, 0) : QColor(255, 0, 0);

        painter.setPen(dirColor);
        painter.drawText(10, statsY, QString("当前动量: %.2f (%1)").arg(latestMomentum).arg(direction));
        statsY += 15;
    }

    // Draw momentum strength
    if (!indicatorLine1_.isEmpty()) {
        double momentum = qAbs(indicatorLine1_.last().y());
        QString strength;
        QColor strengthColor;

        if (momentum > 50) {
            strength = "强动量";
            strengthColor = QColor(255, 100, 100);
        } else if (momentum > 20) {
            strength = "中等动量";
            strengthColor = QColor(255, 255, 100);
        } else {
            strength = "弱动量";
            strengthColor = QColor(100, 255, 100);
        }

        painter.setPen(strengthColor);
        painter.drawText(10, statsY, QString("动量强度: %1").arg(strength));
        statsY += 15;
    }

    // Draw explanation
    painter.setPen(QColor(180, 180, 180));
    painter.setFont(QFont("Microsoft YaHei", 8));
    painter.drawText(10, statsY, "说明: 动量指标反映价格变化的速度和幅度");
    statsY += 12;
    painter.drawText(10, statsY, "信号:");
    statsY += 12;
    painter.setPen(QColor(0, 255, 0));
    painter.drawText(20, statsY, "正值: 上涨动量，买入信号增强");
    statsY += 12;
    painter.setPen(QColor(255, 0, 0));
    painter.drawText(20, statsY, "负值: 下跌动量，卖出信号增强");
}

// Helper methods for drawing complex charts
void AnalysisChartWidget::drawCandlestickWithOverlays(QPainter& painter, const QRect& chartRect, bool isSMA) {
    // Draw K-lines
    drawCandlestickOverlay(painter, chartRect);

    // Draw moving averages
    QVector<QColor> colors = {QColor(255, 255, 0), QColor(0, 255, 255), QColor(255, 128, 0), QColor(128, 128, 255)};
    QStringList labels = {"SMA5/EMA12", "SMA20/EMA26", "SMA50/EMA50", "SMA200"};

    QVector<QVector<QPointF>> lines;
    if (isSMA) {
        lines = {indicatorLine1_, indicatorLine2_, indicatorLine3_, indicatorLine4_};
    } else {
        lines = {indicatorLine1_, indicatorLine2_, indicatorLine3_};
        labels = {"EMA12", "EMA26", "EMA50"};
    }

    drawIndicatorLines(painter, chartRect, lines, colors, labels);
}

void AnalysisChartWidget::drawCandlestickChartOnly(QPainter& painter, const QRect& chartRect) {
    drawCandlestickOverlay(painter, chartRect);
}

void AnalysisChartWidget::drawVolumeBars(QPainter& painter, const QRect& chartRect) {
    if (klineData_.isEmpty()) return;

    // Calculate volume range
    double maxVolume = 0;
    for (const auto& kline : klineData_) {
        maxVolume = qMax(maxVolume, kline.volume);
    }

    painter.setPen(QColor(100, 100, 100));
    painter.setBrush(QColor(100, 100, 100));

    double barWidth = chartRect.width() / static_cast<double>(klineData_.size());
    for (int i = 0; i < klineData_.size(); ++i) {
        double volumeRatio = klineData_[i].volume / maxVolume;
        double barHeight = volumeRatio * chartRect.height();
        double x = chartRect.left() + i * barWidth;
        double y = chartRect.bottom() - barHeight;

        QRectF barRect(x, y, barWidth * 0.8, barHeight);
        painter.drawRect(barRect);
    }
}

void AnalysisChartWidget::drawOscillatorChart(QPainter& painter, const QRect& chartRect,
                                            const QVector<QPointF>& data, const QString& label,
                                            double minValue, double maxValue, const QColor& lineColor) {
    if (data.isEmpty()) return;

    // Draw background and grid
    painter.fillRect(chartRect, QColor(30, 30, 30));
    drawGrid(painter, chartRect, 0, data.size(), minValue, maxValue);

    // Draw center line (0 for momentum, 50 for RSI)
    double centerY = mapToChart(QPointF(0, (minValue + maxValue) / 2), chartRect, 0, data.size(), minValue, maxValue).y();
    painter.setPen(QColor(128, 128, 128));
    painter.drawLine(chartRect.left(), centerY, chartRect.right(), centerY);

    // Draw data line
    painter.setPen(QPen(lineColor, 2));
    for (int i = 1; i < data.size(); ++i) {
        QPointF p1 = mapToChart(QPointF(i-1, data[i-1].y()), chartRect, 0, data.size(), minValue, maxValue);
        QPointF p2 = mapToChart(QPointF(i, data[i].y()), chartRect, 0, data.size(), minValue, maxValue);
        painter.drawLine(p1, p2);
    }

    // Draw overbought/oversold lines for RSI
    if (label == "RSI") {
        double overboughtY = mapToChart(QPointF(0, 70), chartRect, 0, data.size(), minValue, maxValue).y();
        double oversoldY = mapToChart(QPointF(0, 30), chartRect, 0, data.size(), minValue, maxValue).y();

        painter.setPen(QColor(255, 0, 0));
        painter.drawLine(chartRect.left(), overboughtY, chartRect.right(), overboughtY);
        painter.setPen(QColor(0, 255, 0));
        painter.drawLine(chartRect.left(), oversoldY, chartRect.right(), oversoldY);
    }

    // Draw label
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 9));
    painter.drawText(chartRect.left() + 5, chartRect.top() + 15, label);
}

void AnalysisChartWidget::drawMACDHistogramChart(QPainter& painter, const QRect& chartRect) {
    if (histogramData_.isEmpty() || indicatorLine1_.isEmpty() || indicatorLine2_.isEmpty()) return;

    // Draw background
    painter.fillRect(chartRect, QColor(30, 30, 30));

    // Calculate ranges
    double minY = std::numeric_limits<double>::max();
    double maxY = std::numeric_limits<double>::min();
    for (const auto& point : indicatorLine1_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    for (const auto& point : indicatorLine2_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }
    for (const auto& point : histogramData_) {
        minY = qMin(minY, point.y());
        maxY = qMax(maxY, point.y());
    }

    drawGrid(painter, chartRect, 0, indicatorLine1_.size(), minY, maxY);

    // Draw histogram bars
    double barWidth = chartRect.width() / static_cast<double>(histogramData_.size());
    for (int i = 0; i < histogramData_.size(); ++i) {
        double value = histogramData_[i].y();
        QColor barColor = value >= 0 ? QColor(0, 255, 0) : QColor(255, 0, 0);
        painter.setBrush(barColor);
        painter.setPen(barColor);

        QPointF center = mapToChart(QPointF(i, 0), chartRect, 0, histogramData_.size(), minY, maxY);
        QPointF top = mapToChart(QPointF(i, value), chartRect, 0, histogramData_.size(), minY, maxY);

        double height = center.y() - top.y();
        double y = value >= 0 ? top.y() : center.y();
        QRectF barRect(center.x() - barWidth/2, y, barWidth * 0.8, qAbs(height));
        painter.drawRect(barRect);
    }

    // Draw MACD and signal lines
    painter.setPen(QPen(QColor(255, 255, 0), 2)); // MACD line (yellow)
    drawLineChart(painter, chartRect, indicatorLine1_, 0, indicatorLine1_.size(), minY, maxY);

    painter.setPen(QPen(QColor(255, 0, 255), 2)); // Signal line (magenta)
    drawLineChart(painter, chartRect, indicatorLine2_, 0, indicatorLine2_.size(), minY, maxY);

    // Draw labels
    painter.setPen(QColor(255, 255, 255));
    painter.setFont(QFont("Microsoft YaHei", 9));
    painter.drawText(chartRect.left() + 5, chartRect.top() + 15, "MACD");
}

void AnalysisChartWidget::drawBollingerBandsFill(QPainter& painter, const QRect& chartRect) {
    if (upperBand_.isEmpty() || lowerBand_.isEmpty()) return;

    // Calculate price range from K-line data and bands
    double minPrice = std::numeric_limits<double>::max();
    double maxPrice = std::numeric_limits<double>::min();

    for (const auto& kline : klineData_) {
        minPrice = qMin(minPrice, kline.low);
        maxPrice = qMax(maxPrice, kline.high);
    }
    for (const auto& point : upperBand_) {
        minPrice = qMin(minPrice, point.y());
        maxPrice = qMax(maxPrice, point.y());
    }
    for (const auto& point : lowerBand_) {
        minPrice = qMin(minPrice, point.y());
        maxPrice = qMax(maxPrice, point.y());
    }

    double priceRange = maxPrice - minPrice;
    double margin = priceRange * 0.05;
    minPrice -= margin;
    maxPrice += margin;

    // Fill area between upper and lower bands
    QPolygonF polygon;
    for (int i = 0; i < upperBand_.size(); ++i) {
        QPointF upperPoint = mapToChart(upperBand_[i], chartRect, 0, upperBand_.size(),
                                       minPrice, maxPrice);
        polygon.append(upperPoint);
    }
    for (int i = lowerBand_.size() - 1; i >= 0; --i) {
        QPointF lowerPoint = mapToChart(lowerBand_[i], chartRect, 0, lowerBand_.size(),
                                       minPrice, maxPrice);
        polygon.append(lowerPoint);
    }

    painter.setBrush(QColor(0, 100, 0, 50)); // Semi-transparent green
    painter.setPen(Qt::NoPen);
    painter.drawPolygon(polygon);
}

void AnalysisChartWidget::drawCandlestickOverlay(QPainter& painter, const QRect& chartRect) {
    if (klineData_.isEmpty()) return;

    // Calculate price range
    double minPrice = std::numeric_limits<double>::max();
    double maxPrice = std::numeric_limits<double>::min();
    for (const auto& kline : klineData_) {
        minPrice = qMin(minPrice, kline.low);
        maxPrice = qMax(maxPrice, kline.high);
    }

    double priceRange = maxPrice - minPrice;
    double margin = priceRange * 0.05;
    minPrice -= margin;
    maxPrice += margin;

    // Draw candlesticks
    double candleWidth = chartRect.width() / static_cast<double>(klineData_.size());
    for (int i = 0; i < klineData_.size(); ++i) {
        const StockKLine& kline = klineData_[i];
        double x = chartRect.left() + i * candleWidth + candleWidth / 2;

        // Calculate candle body
        double openY = mapToChart(QPointF(0, kline.open), chartRect, 0, klineData_.size(), minPrice, maxPrice).y();
        double closeY = mapToChart(QPointF(0, kline.close), chartRect, 0, klineData_.size(), minPrice, maxPrice).y();
        double highY = mapToChart(QPointF(0, kline.high), chartRect, 0, klineData_.size(), minPrice, maxPrice).y();
        double lowY = mapToChart(QPointF(0, kline.low), chartRect, 0, klineData_.size(), minPrice, maxPrice).y();

        // Draw shadow (wick)
        painter.setPen(QColor(200, 200, 200));
        painter.drawLine(QPointF(x, highY), QPointF(x, lowY));

        // Draw body
        double bodyTop = qMin(openY, closeY);
        double bodyBottom = qMax(openY, closeY);
        double bodyHeight = bodyBottom - bodyTop;
        QColor bodyColor = kline.close >= kline.open ? QColor(0, 255, 0) : QColor(255, 0, 0);

        QRectF bodyRect(x - candleWidth * 0.3, bodyTop, candleWidth * 0.6, bodyHeight);
        painter.fillRect(bodyRect, bodyColor);
        painter.setPen(bodyColor);
        painter.drawRect(bodyRect);
    }
}

void AnalysisChartWidget::drawIndicatorLines(QPainter& painter, const QRect& chartRect,
                                           const QVector<QVector<QPointF>>& lines,
                                           const QVector<QColor>& colors,
                                           const QStringList& labels) {
    if (lines.size() != colors.size() || lines.size() != labels.size()) return;

    // Calculate price range from K-line data
    double minPrice = std::numeric_limits<double>::max();
    double maxPrice = std::numeric_limits<double>::min();
    for (const auto& kline : klineData_) {
        minPrice = qMin(minPrice, kline.low);
        maxPrice = qMax(maxPrice, kline.high);
    }

    for (int lineIdx = 0; lineIdx < lines.size(); ++lineIdx) {
        const auto& line = lines[lineIdx];
        if (line.isEmpty()) continue;

        painter.setPen(QPen(colors[lineIdx], 2));
        for (int i = 1; i < line.size(); ++i) {
            QPointF p1 = mapToChart(line[i-1], chartRect, 0, klineData_.size(), minPrice, maxPrice);
            QPointF p2 = mapToChart(line[i], chartRect, 0, klineData_.size(), minPrice, maxPrice);
            painter.drawLine(p1, p2);
        }
    }

    // Draw legend
    painter.setFont(QFont("Microsoft YaHei", 8));
    int legendY = chartRect.top() + 20;
    for (int i = 0; i < labels.size(); ++i) {
        painter.setPen(colors[i]);
        painter.drawText(chartRect.right() - 80, legendY + i * 15, labels[i]);
    }
}

void AnalysisChartWidget::drawLineChart(QPainter& painter, const QRect& chartRect,
                                     const QVector<QPointF>& data, double minX, double maxX,
                                     double minY, double maxY) {
    if (data.size() < 2) return;

    for (int i = 1; i < data.size(); ++i) {
        QPointF p1 = mapToChart(data[i-1], chartRect, minX, maxX, minY, maxY);
        QPointF p2 = mapToChart(data[i], chartRect, minX, maxX, minY, maxY);
        painter.drawLine(p1, p2);
    }
}

