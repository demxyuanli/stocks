#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QTextEdit>
#include <QPainter>
#include <QVector>
#include <QDateTime>
#include <QPointF>
#include <QString>

// Forward declarations
struct SquareRootAnalysisResult;
struct GravityModelAnalysisResult;
struct PriceImpactAnalysisResult;
struct CandlestickPatternAnalysisResult;
struct StrategyResult;
struct MLPredictionResult;
struct StockKLine;

// Chart widget for displaying analysis results
class AnalysisChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit AnalysisChartWidget(QWidget *parent = nullptr);
    ~AnalysisChartWidget();

    // Display analysis results
    void displaySquareRootAnalysis(const SquareRootAnalysisResult& result, const QVector<StockKLine>& klineData);
    void displayGravityModelAnalysis(const GravityModelAnalysisResult& result, const QVector<StockKLine>& klineData);
    void displayCandlestickPatternAnalysis(const CandlestickPatternAnalysisResult& result, const QVector<StockKLine>& klineData);
    void displayPriceImpactAnalysis(const PriceImpactAnalysisResult& result);
    
    // Display technical indicators
    void displaySMAChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& sma5, const QVector<QPointF>& sma20, const QVector<QPointF>& sma50, const QVector<QPointF>& sma200);
    void displayEMAChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& ema12, const QVector<QPointF>& ema26, const QVector<QPointF>& ema50);
    void displayRSIChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& rsiValues);
    void displayMACDChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& macdLine, const QVector<QPointF>& signalLine, const QVector<QPointF>& histogram);
    void displayBollingerBandsChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& upperBand, const QVector<QPointF>& middleBand, const QVector<QPointF>& lowerBand);
    void displayVWAPChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& vwapValues);
    void displayMomentumChart(const QVector<StockKLine>& klineData, const QVector<QPointF>& momentumValues);

    // Display strategy and ML prediction charts
    void displayStrategyChart(const StrategyResult& strategyResult, const QVector<StockKLine>& klineData, const QString& title);
    void displayMLPredictionChart(const QVector<MLPredictionResult>& predictions, const QVector<StockKLine>& klineData, const QString& title);
    
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString chartType_;  // "square_root", "gravity", "price_impact", "candlestick", "strategy", "ml_prediction"
    QVector<QPointF> dataPoints_;
    QString title_;
    QString xAxisLabel_;
    QString yAxisLabel_;
    
    // Strategy chart data
    QVector<QPointF> pricePoints_;      // Historical price points
    QVector<QPointF> buySignals_;       // Buy signal points
    QVector<QPointF> sellSignals_;      // Sell signal points
    QVector<QPointF> maFastPoints_;     // Fast MA points (for trend following)
    QVector<QPointF> maSlowPoints_;     // Slow MA points (for trend following)
    
    // ML prediction chart data
    QVector<QPointF> historicalPoints_; // Historical price points
    QVector<QPointF> predictionPoints_;  // Prediction points
    
    // Analysis chart data (for square root, gravity, candlestick)
    QVector<QPointF> historicalDataPoints_;  // Historical data points (for time series)
    QVector<QPointF> predictionDataPoints_; // Prediction data points (for time series)
    QDateTime chartStartDate_;              // Start date for X-axis calculation

    // Technical indicators data
    QVector<StockKLine> klineData_;          // K-line data for candlestick charts
    QVector<QPointF> indicatorLine1_;        // Primary indicator line (e.g., SMA5, EMA12, RSI)
    QVector<QPointF> indicatorLine2_;        // Secondary indicator line (e.g., SMA20, EMA26)
    QVector<QPointF> indicatorLine3_;        // Tertiary indicator line (e.g., SMA50)
    QVector<QPointF> indicatorLine4_;        // Quaternary indicator line (e.g., SMA200)
    QVector<QPointF> upperBand_;            // Upper band (for Bollinger Bands)
    QVector<QPointF> lowerBand_;            // Lower band (for Bollinger Bands)
    QVector<QPointF> histogramData_;        // Histogram data (for MACD)
    QString indicatorName_;                 // Name of the indicator (SMA, EMA, RSI, etc.)
    
    void drawChart(QPainter& painter);
    void drawSquareRootChart(QPainter& painter);
    void drawGravityChart(QPainter& painter);
    void drawPriceImpactChart(QPainter& painter);
    void drawCandlestickChart(QPainter& painter);
    void drawSMAChart(QPainter& painter);
    void drawEMAChart(QPainter& painter);
    void drawRSIChart(QPainter& painter);
    void drawMACDChart(QPainter& painter);
    void drawBollingerBandsChart(QPainter& painter);
    void drawVWAPChart(QPainter& painter);
    void drawMomentumChart(QPainter& painter);
    void drawStrategyChart(QPainter& painter);
    void drawMLPredictionChart(QPainter& painter);
    
    // Helper methods
    void drawAxes(QPainter& painter, const QRect& chartRect, double minX, double maxX, double minY, double maxY);
    void drawGrid(QPainter& painter, const QRect& chartRect, double minX, double maxX, double minY, double maxY);
    QPointF mapToChart(const QPointF& point, const QRect& chartRect, double minX, double maxX, double minY, double maxY);

    // Helper methods for technical indicators
    void drawCandlestickWithOverlays(QPainter& painter, const QRect& chartRect, bool isSMA);
    void drawCandlestickChartOnly(QPainter& painter, const QRect& chartRect);
    void drawVolumeBars(QPainter& painter, const QRect& chartRect);
    void drawOscillatorChart(QPainter& painter, const QRect& chartRect,
                            const QVector<QPointF>& data, const QString& label,
                            double minValue, double maxValue, const QColor& lineColor);
    void drawMACDHistogramChart(QPainter& painter, const QRect& chartRect);
    void drawBollingerBandsFill(QPainter& painter, const QRect& chartRect);
    void drawCandlestickOverlay(QPainter& painter, const QRect& chartRect);
    void drawIndicatorLines(QPainter& painter, const QRect& chartRect,
                           const QVector<QVector<QPointF>>& lines,
                           const QVector<QColor>& colors,
                           const QStringList& labels);
    void drawLineChart(QPainter& painter, const QRect& chartRect,
                     const QVector<QPointF>& data, double minX, double maxX,
                     double minY, double maxY);
};

// Analysis result display widget (contains text and chart)
class AnalysisResultWidget : public QWidget {
    Q_OBJECT

public:
    explicit AnalysisResultWidget(const QString& algorithmName, QWidget *parent = nullptr);
    ~AnalysisResultWidget();

    void setTextContent(const QString& text);
    void setChartData(const QString& chartType, const QVariant& data);
    void clear();
    
    AnalysisChartWidget* getChartWidget();

private:
    QHBoxLayout *layout_;
    QSplitter *contentSplitter_;
    QTextEdit *textEdit_;
    AnalysisChartWidget *chartWidget_;
    QString algorithmName_;
};

