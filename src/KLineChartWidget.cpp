#include "KLineChartWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QDebug>
#include <algorithm>
#include <cmath>

KLineChartWidget::KLineChartWidget(QWidget *parent)
    : QWidget(parent)
    , klineType_(Daily)  // 默认日K
    , visibleStart_(0)
    , visibleCount_(100)  // 默认显示100条K线
    , minPrice_(0.0)
    , maxPrice_(0.0)
    , priceRange_(0.0)
    , showCrosshair_(false)
    , hoveredIndex_(-1)
    , isDragging_(false)
    , backgroundColor_(QColor(20, 20, 20))
    , gridColor_(QColor(60, 60, 60))
    , upColor_(QColor(255, 80, 80))      // 红色（上涨/阳线）
    , downColor_(QColor(80, 255, 80))   // 绿色（下跌/阴线）
    , textColor_(QColor(200, 200, 200))
    , hollowUpCandle_(false)  // 默认使用实心K线，设为true可使用空心阳线
{
    setMouseTracking(true);
    setMinimumSize(400, 300);
}

KLineChartWidget::~KLineChartWidget() {
}

void KLineChartWidget::setKLineData(const QVector<StockKLine>& data) {
    klineData_ = data;
    // Ensure data is sorted by time (ascending) for proper X-axis display
    // This ensures K-line chart always shows time progression from left to right
    // regardless of table sorting
    std::sort(klineData_.begin(), klineData_.end(),
              [](const StockKLine& a, const StockKLine& b) {
                  return a.dateTime < b.dateTime;
              });
    
    // 清空之前的聚合数据
    aggregatedData_.clear();
    
    // 根据K线类型聚合数据
    aggregateKLineData();
    
    // 根据K线类型选择使用原始数据还是聚合数据
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    
    calculatePriceRange();

    // 如果数据量不超过默认可见数量，显示全部数据
    int dataSize = displayData.size();
    if (dataSize <= 100) {  // 100是默认的visibleCount_
        visibleStart_ = 0;
        visibleCount_ = dataSize;
    } else {
        // 数据量很大时，显示最近的部分，但允许用户滚动查看更多
        visibleStart_ = qMax(0, dataSize - 100);
        visibleCount_ = 100;
    }

    update();
}

void KLineChartWidget::setKLineType(KLineType type) {
    if (klineType_ != type) {
        klineType_ = type;
        if (!klineData_.isEmpty()) {
            // 清空之前的聚合数据
            aggregatedData_.clear();
            // 重新聚合数据
            aggregateKLineData();
            
            // 根据新的K线类型调整显示范围
            const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
            int dataSize = displayData.size();
            
            // 重置显示范围
            if (dataSize <= 100) {
                visibleStart_ = 0;
                visibleCount_ = dataSize;
            } else {
                visibleStart_ = qMax(0, dataSize - 100);
                visibleCount_ = 100;
            }
            
            calculatePriceRange();
            update();
        }
    }
}

void KLineChartWidget::aggregateKLineData() {
    aggregatedData_.clear();
    
    if (klineData_.isEmpty()) {
        return;
    }
    
    if (klineType_ == Daily || klineType_ == Minute) {
        // 日K和分时图直接使用原始数据，不需要聚合
        return;
    }
    
    if (klineType_ == FiveDay) {
        // 5日K：每5个交易日聚合为一条K线
        for (int i = 0; i < klineData_.size(); i += 5) {
            // 确保至少有5条数据，或者处理剩余不足5条的数据
            int endIdx = qMin(i + 5, klineData_.size());
            if (endIdx <= i) break;  // 没有数据可处理
            
            StockKLine aggregated;
            aggregated.dateTime = klineData_[i].dateTime;  // 使用第一天的日期
            aggregated.open = klineData_[i].open;
            aggregated.close = klineData_[endIdx - 1].close;  // 使用最后一条的收盘价
            
            double high = klineData_[i].high;
            double low = klineData_[i].low;
            double volume = 0;
            double amount = 0;
            
            for (int j = i; j < endIdx; ++j) {
                high = qMax(high, klineData_[j].high);
                low = qMin(low, klineData_[j].low);
                volume += klineData_[j].volume;
                amount += klineData_[j].amount;
            }
            
            aggregated.high = high;
            aggregated.low = low;
            aggregated.volume = volume;
            aggregated.amount = amount;
            
            aggregatedData_.append(aggregated);
            
            // 如果剩余数据不足5条，处理完就退出
            if (endIdx < i + 5) break;
        }
    } else if (klineType_ == Yearly) {
        // 年K：每年聚合为一条K线
        QMap<int, QVector<StockKLine>> yearData;  // 按年份分组
        
        for (const StockKLine& kline : klineData_) {
            int year = kline.dateTime.date().year();
            yearData[year].append(kline);
        }
        
        for (auto it = yearData.begin(); it != yearData.end(); ++it) {
            const QVector<StockKLine>& yearKlines = it.value();
            if (yearKlines.isEmpty()) continue;
            
            StockKLine aggregated;
            aggregated.dateTime = yearKlines.first().dateTime;  // 使用第一天的日期
            aggregated.open = yearKlines.first().open;
            aggregated.close = yearKlines.last().close;
            
            double high = yearKlines.first().high;
            double low = yearKlines.first().low;
            double volume = 0;
            double amount = 0;
            
            for (const StockKLine& kline : yearKlines) {
                high = qMax(high, kline.high);
                low = qMin(low, kline.low);
                volume += kline.volume;
                amount += kline.amount;
            }
            
            aggregated.high = high;
            aggregated.low = low;
            aggregated.volume = volume;
            aggregated.amount = amount;
            
            aggregatedData_.append(aggregated);
        }
    }
}

void KLineChartWidget::clearData() {
    klineData_.clear();
    aggregatedData_.clear();
    visibleStart_ = 0;
    visibleCount_ = 0;
    hoveredIndex_ = -1;
    update();
}

void KLineChartWidget::setVisibleRange(int startIndex, int count) {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (displayData.isEmpty()) return;
    
    visibleStart_ = qBound(0, startIndex, displayData.size() - 1);
    visibleCount_ = qBound(1, count, displayData.size() - visibleStart_);
    
    calculatePriceRange();
    update();
}

void KLineChartWidget::zoomIn() {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (visibleCount_ > 10) {
        visibleCount_ = qMax(10, visibleCount_ / 2);
        if (visibleStart_ + visibleCount_ > displayData.size()) {
            visibleStart_ = displayData.size() - visibleCount_;
        }
        calculatePriceRange();
        update();
    }
}

void KLineChartWidget::zoomOut() {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (visibleCount_ < displayData.size()) {
        visibleCount_ = qMin(displayData.size(), visibleCount_ * 2);
        if (visibleStart_ + visibleCount_ > displayData.size()) {
            visibleStart_ = displayData.size() - visibleCount_;
        }
        calculatePriceRange();
        update();
    }
}

void KLineChartWidget::resetZoom() {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (displayData.isEmpty()) return;
    
    visibleCount_ = qMin(50, displayData.size());
    visibleStart_ = qMax(0, displayData.size() - visibleCount_);
    calculatePriceRange();
    update();
}

int KLineChartWidget::getVisibleStart() const {
    return visibleStart_;
}

int KLineChartWidget::getVisibleCount() const {
    return visibleCount_;
}

int KLineChartWidget::getTotalCount() const {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    return displayData.size();
}

void KLineChartWidget::calculatePriceRange() {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    
    if (displayData.isEmpty() || visibleCount_ == 0) {
        minPrice_ = 0.0;
        maxPrice_ = 0.0;
        priceRange_ = 0.0;
        return;
    }
    
    int endIndex = qMin(visibleStart_ + visibleCount_, displayData.size());
    minPrice_ = std::numeric_limits<double>::max();
    maxPrice_ = 0.0;
    
    for (int i = visibleStart_; i < endIndex; ++i) {
        const StockKLine& kline = displayData[i];
        minPrice_ = qMin(minPrice_, kline.low);
        maxPrice_ = qMax(maxPrice_, kline.high);
    }
    
    // 添加一些边距
    double margin = (maxPrice_ - minPrice_) * 0.1;
    minPrice_ -= margin;
    maxPrice_ += margin;
    priceRange_ = maxPrice_ - minPrice_;
}

void KLineChartWidget::calculateChartArea() {
    int width = this->width();
    int height = this->height();
    
    // 价格标签区域（左侧）
    int priceLabelWidth = 80;
    // 时间标签区域（底部）
    int timeLabelHeight = 30;
    // 成交量区域（底部，占30%）
    int volumeHeight = (height - timeLabelHeight) / 3;
    // K线图区域（顶部，占70%）
    int klineHeight = (height - timeLabelHeight) - volumeHeight;
    
    priceArea_ = QRectF(0, 0, priceLabelWidth, klineHeight);
    chartArea_ = QRectF(priceLabelWidth, 0, width - priceLabelWidth, klineHeight);
    volumeArea_ = QRectF(priceLabelWidth, klineHeight, width - priceLabelWidth, volumeHeight);
    timeArea_ = QRectF(priceLabelWidth, klineHeight + volumeHeight, width - priceLabelWidth, timeLabelHeight);
}

void KLineChartWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    // 填充背景
    painter.fillRect(rect(), backgroundColor_);
    
    // 根据K线类型选择使用原始数据还是聚合数据
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    
    if (displayData.isEmpty() || visibleCount_ == 0) {
        painter.setPen(textColor_);
        painter.drawText(rect(), Qt::AlignCenter, "暂无数据");
        return;
    }
    
    calculateChartArea();
    
    // 绘制网格
    drawGrid(painter);
    
    // 分时图只绘制折线和成交量，不绘制K线
    if (klineType_ == Minute) {
        // 分时图：先绘制收盘价折线，再绘制成交量
        drawClosePriceLine(painter);
        
        int endIndex = qMin(visibleStart_ + visibleCount_, displayData.size());
        for (int i = visibleStart_; i < endIndex; ++i) {
            const StockKLine& kline = displayData[i];
            drawVolume(painter, kline, i);
        }
    } else {
        // 其他类型：绘制K线和成交量
        int endIndex = qMin(visibleStart_ + visibleCount_, displayData.size());
        for (int i = visibleStart_; i < endIndex; ++i) {
            const StockKLine& kline = displayData[i];
            drawKLine(painter, kline, i);
            drawVolume(painter, kline, i);
        }
        
        // 绘制收盘价折线
        drawClosePriceLine(painter);
    }

    // 绘制十字线
    if (showCrosshair_ && hoveredIndex_ >= 0 && hoveredIndex_ < displayData.size()) {
        drawCrosshair(painter);
    }
}

void KLineChartWidget::drawGrid(QPainter& painter) {
    // 加密网格线：增加网格线数量
    // 水平网格线（价格）- 增加到10条
    int horizontalGridLines = 10;
    painter.setPen(QPen(gridColor_, 1, Qt::DashLine));
    
    for (int i = 0; i <= horizontalGridLines; ++i) {
        double price = maxPrice_ - (priceRange_ * i / horizontalGridLines);
        double y = chartArea_.top() + (chartArea_.height() * i / horizontalGridLines);

        // 只在主要网格线位置显示价格标签（每2条显示一次，避免过于密集）
        if (i % 2 == 0) {
            painter.setPen(textColor_);
            QRectF labelRect(priceArea_.left(), y - 8, priceArea_.width(), 16);
            painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter, formatPrice(price));
        }

        // 绘制所有网格线
        painter.setPen(QPen(gridColor_, 1, Qt::DashLine));
        painter.drawLine(chartArea_.left(), y, chartArea_.right(), y);
    }
    
    // 垂直网格线（时间）- 增加到10条
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (visibleCount_ > 0 && !displayData.isEmpty()) {
        int verticalGridLines = qMin(10, visibleCount_);
        for (int i = 0; i <= verticalGridLines; ++i) {
            int index = visibleStart_ + (visibleCount_ * i / verticalGridLines);
            if (index >= displayData.size()) continue;
            
            double x = chartArea_.left() + (chartArea_.width() * i / verticalGridLines);
            
            // 只在主要网格线位置显示时间标签（每2条显示一次）
            if (i % 2 == 0) {
                painter.setPen(textColor_);
                QString timeStr = formatTime(displayData[index].dateTime);
                // 分时图时间标签更紧凑
                int labelWidth = (klineType_ == Minute) ? 40 : 60;
                painter.drawText(x - labelWidth/2, timeArea_.top(), labelWidth, timeArea_.height(),
                               Qt::AlignCenter, timeStr);
            }
            
            // 绘制所有网格线
            painter.setPen(QPen(gridColor_, 1, Qt::DashLine));
            painter.drawLine(x, chartArea_.top(), x, chartArea_.bottom() + volumeArea_.height());
        }
    }
}

void KLineChartWidget::drawKLine(QPainter& painter, const StockKLine& kline, int index) {
    if (priceRange_ == 0.0) return;
    
    // Validate K-line data
    if (kline.high < kline.low || kline.open < kline.low || kline.open > kline.high ||
        kline.close < kline.low || kline.close > kline.high) {
        qWarning() << "drawKLine: Invalid K-line data at index" << index;
        return;
    }
    
    int relativeIndex = index - visibleStart_;
    double x = chartArea_.left() + (chartArea_.width() * relativeIndex / visibleCount_);
    double candleWidth = chartArea_.width() / visibleCount_ * 0.8;
    double halfWidth = candleWidth / 2.0;
    
    // 判断涨跌（阳线：收盘价 >= 开盘价；阴线：收盘价 < 开盘价）
    bool isUp = kline.close >= kline.open;
    QColor color = isUp ? upColor_ : downColor_;
    
    // 计算价格坐标（Y坐标，从上到下递增）
    double openY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.open) / priceRange_;
    double closeY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.close) / priceRange_;
    double highY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.high) / priceRange_;
    double lowY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.low) / priceRange_;
    
    // 实体（Body）：开盘价与收盘价之间的矩形部分
    double bodyTopY = qMin(openY, closeY);      // 实体顶部（较小的Y值，对应较高价格）
    double bodyBottomY = qMax(openY, closeY);   // 实体底部（较大的Y值，对应较低价格）
    double bodyHeight = qMax(1.0, bodyBottomY - bodyTopY);  // 实体高度，至少1像素
    
    // 特殊情况：十字星（开盘价 ≈ 收盘价）
    // 如果开盘价和收盘价非常接近（小于价格范围的0.1%），视为十字星
    bool isDoji = std::abs(kline.close - kline.open) < (maxPrice_ - minPrice_) * 0.001;
    
    painter.setPen(QPen(color, 1));
    
    // 绘制上影线（Upper Shadow/Wick）：从实体顶部延伸到最高价
    // 上影线表示多头试探高点但未能维持
    if (kline.high > qMax(kline.open, kline.close)) {
        double upperShadowTop = highY;
        double upperShadowBottom = bodyTopY;
        painter.drawLine(x, upperShadowTop, x, upperShadowBottom);
    }
    
    // 绘制下影线（Lower Shadow/Wick）：从实体底部延伸到最低价
    // 下影线表示空头试探低点但未能维持
    if (kline.low < qMin(kline.open, kline.close)) {
        double lowerShadowTop = bodyBottomY;
        double lowerShadowBottom = lowY;
        painter.drawLine(x, lowerShadowTop, x, lowerShadowBottom);
    }
    
    // 绘制实体（Body）
    // 阳线（上涨）：通常为红色或空心，实体越长表明买盘力量越强
    // 阴线（下跌）：通常为绿色或实心，实体越长表明卖盘力量越强
    if (isDoji) {
        // 十字星：实体很小，用横线表示
        painter.setPen(QPen(color, 1));
        painter.drawLine(x - halfWidth, bodyTopY, x + halfWidth, bodyTopY);
    } else {
        // 正常K线：绘制矩形实体
        if (isUp) {
            // 阳线：根据设置选择空心或实心
            // 传统风格：空心阳线（只绘制边框），现代风格：实心阳线
            if (hollowUpCandle_) {
                // 空心阳线：只绘制边框，不填充
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(color, 1));
            } else {
                // 实心阳线：填充
                painter.setBrush(QBrush(color));
            }
        } else {
            // 阴线：实心填充（传统和现代风格都是实心）
            painter.setBrush(QBrush(color));
        }
        
        painter.drawRect(QRectF(x - halfWidth, bodyTopY, candleWidth, bodyHeight));
    }
}

void KLineChartWidget::drawVolume(QPainter& painter, const StockKLine& kline, int index) {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (displayData.isEmpty()) return;
    
    // 计算最大成交量
    double maxVolume = 0.0;
    int endIndex = qMin(visibleStart_ + visibleCount_, displayData.size());
    for (int i = visibleStart_; i < endIndex; ++i) {
        maxVolume = qMax(maxVolume, displayData[i].volume);
    }
    
    if (maxVolume == 0.0) return;
    
    int relativeIndex = index - visibleStart_;
    double x = volumeArea_.left() + (volumeArea_.width() * relativeIndex / visibleCount_);
    double barWidth = volumeArea_.width() / visibleCount_ * 0.8;
    double halfWidth = barWidth / 2.0;
    
    double height = volumeArea_.height() * (kline.volume / maxVolume);
    double y = volumeArea_.bottom() - height;
    
    // 涨跌颜色
    bool isUp = kline.close >= kline.open;
    QColor color = isUp ? upColor_ : downColor_;
    
    painter.setPen(QPen(color, 1));
    painter.setBrush(QBrush(color));
    painter.drawRect(QRectF(x - halfWidth, y, barWidth, height));
}

void KLineChartWidget::setHollowUpCandle(bool hollow) {
    if (hollowUpCandle_ != hollow) {
        hollowUpCandle_ = hollow;
        update();
    }
}

bool KLineChartWidget::isHollowUpCandle() const {
    return hollowUpCandle_;
}

void KLineChartWidget::drawClosePriceLine(QPainter& painter) {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (visibleCount_ < 2 || displayData.isEmpty()) return;  // 至少需要2个点才能画线

    // 分时图使用更粗的线条和不同颜色
    if (klineType_ == Minute) {
        painter.setPen(QPen(QColor(100, 150, 255), 2));  // 分时图用蓝色粗线
    } else {
        painter.setPen(QPen(QColor(180, 180, 180), 1));  // 其他用浅灰色细线
    }

    int endIndex = qMin(visibleStart_ + visibleCount_, (int)displayData.size());
    QPointF lastPoint;
    bool firstPoint = true;

    // 计算均价（仅用于分时图）
    double avgPrice = 0.0;
    if (klineType_ == Minute && !displayData.isEmpty()) {
        double sum = 0.0;
        int count = 0;
        for (int i = visibleStart_; i < endIndex; ++i) {
            sum += displayData[i].close;
            count++;
        }
        if (count > 0) {
            avgPrice = sum / count;
        }
    }

    for (int i = visibleStart_; i < endIndex; ++i) {
        const StockKLine& kline = displayData[i];

        // Calculate X coordinate (center of K-line)
        double x = chartArea_.left() + (chartArea_.width() * (i - visibleStart_)) / visibleCount_
                 + chartArea_.width() / visibleCount_ / 2;

        // Calculate Y coordinate (close price)
        double priceY = chartArea_.top() + (chartArea_.height() * (maxPrice_ - kline.close) / priceRange_);

        QPointF currentPoint(x, priceY);

        if (!firstPoint) {
            // Draw line segment
            painter.drawLine(lastPoint, currentPoint);
        }

        lastPoint = currentPoint;
        firstPoint = false;
    }
    
    // 分时图绘制均价线
    if (klineType_ == Minute && avgPrice > 0) {
        double avgY = chartArea_.top() + (chartArea_.height() * (maxPrice_ - avgPrice) / priceRange_);
        painter.setPen(QPen(QColor(255, 200, 0), 1, Qt::DashLine));  // 黄色虚线
        painter.drawLine(chartArea_.left(), avgY, chartArea_.right(), avgY);
        
        // 显示均价标签
        painter.setPen(textColor_);
        painter.setFont(QFont("Microsoft YaHei", 8));
        QString avgText = QString("均价: %1").arg(formatPrice(avgPrice));
        painter.drawText(QRectF(chartArea_.right() - 100, avgY - 10, 95, 20), 
                        Qt::AlignRight | Qt::AlignVCenter, avgText);
    }
}

void KLineChartWidget::drawCrosshair(QPainter& painter) {
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    if (hoveredIndex_ < 0 || hoveredIndex_ >= displayData.size()) return;
    
    const StockKLine& kline = displayData[hoveredIndex_];
    
    int relativeIndex = hoveredIndex_ - visibleStart_;
    double x = chartArea_.left() + (chartArea_.width() * relativeIndex / visibleCount_);
    
    painter.setPen(QPen(textColor_, 1, Qt::DashLine));
    
    // 垂直线
    painter.drawLine(x, chartArea_.top(), x, chartArea_.bottom() + volumeArea_.height() + timeArea_.height());
    
    // 水平线（价格）
    double priceY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.close) / priceRange_;
    painter.drawLine(chartArea_.left(), priceY, chartArea_.right(), priceY);
    
    // 显示信息
    QString info = QString("日期: %1\n价格: %2\n涨跌: %3%")
                  .arg(formatTime(kline.dateTime))
                  .arg(formatPrice(kline.close))
                  .arg(QString::number((kline.close - kline.open) / kline.open * 100.0, 'f', 2));
    
    QRectF infoRect(mousePos_.x() + 10, mousePos_.y() - 50, 150, 60);
    painter.fillRect(infoRect, QColor(0, 0, 0, 200));
    painter.setPen(textColor_);
    painter.drawText(infoRect, Qt::AlignLeft | Qt::AlignTop, info);
}

void KLineChartWidget::drawPriceLabel(QPainter& painter, double price, const QPointF& point) {
    painter.setPen(textColor_);
    painter.drawText(point, formatPrice(price));
}

void KLineChartWidget::drawTimeLabel(QPainter& painter, const QDateTime& time, const QPointF& point) {
    painter.setPen(textColor_);
    painter.drawText(point, formatTime(time));
}

QPointF KLineChartWidget::priceToPoint(const StockKLine& kline, int index) const {
    int relativeIndex = index - visibleStart_;
    double x = chartArea_.left() + (chartArea_.width() * relativeIndex / visibleCount_);
    double y = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.close) / priceRange_;
    return QPointF(x, y);
}

QPointF KLineChartWidget::volumeToPoint(const StockKLine& kline, int index) const {
    int relativeIndex = index - visibleStart_;
    double x = volumeArea_.left() + (volumeArea_.width() * relativeIndex / visibleCount_);
    // Volume point calculation would go here
    return QPointF(x, volumeArea_.bottom());
}

int KLineChartWidget::pointToIndex(const QPointF& point) const {
    if (!chartArea_.contains(point) || visibleCount_ == 0) {
        return -1;
    }
    
    double relativeX = point.x() - chartArea_.left();
    int index = visibleStart_ + (relativeX / chartArea_.width() * visibleCount_);
    
    return qBound(visibleStart_, index, visibleStart_ + visibleCount_ - 1);
}

void KLineChartWidget::mouseMoveEvent(QMouseEvent* event) {
    mousePos_ = event->pos();
    
    // 如果正在拖拽，处理左右移动
    if (isDragging_ && event->buttons() & Qt::LeftButton) {
        calculateChartArea();
        
        // 计算鼠标移动的距离（以数据条数计算）
        double deltaX = dragStartPos_.x() - mousePos_.x();
        double pixelsPerDataPoint = chartArea_.width() / visibleCount_;
        int dataPointsDelta = static_cast<int>(deltaX / pixelsPerDataPoint);
        
        // 计算新的起始索引
        int newVisibleStart = dragStartVisibleStart_ + dataPointsDelta;
        
        // 确保不超出数据范围
        const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
        if (newVisibleStart < 0) {
            newVisibleStart = 0;
        } else if (newVisibleStart + visibleCount_ > displayData.size()) {
            newVisibleStart = displayData.size() - visibleCount_;
        }
        
        // 更新显示范围
        if (newVisibleStart != visibleStart_) {
            visibleStart_ = newVisibleStart;
            calculatePriceRange();
            update();
        }
        
        return;
    }
    
    // 正常鼠标移动：显示十字线
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    int index = pointToIndex(mousePos_);
    if (index >= 0 && index < displayData.size()) {
        hoveredIndex_ = index;
        showCrosshair_ = true;
        update();
        
        // 发送信号
        const StockKLine& kline = displayData[index];
        emit klineHovered(kline, QPointF(kline.close, kline.volume));
    } else {
        showCrosshair_ = false;
        hoveredIndex_ = -1;
        update();
    }
}

void KLineChartWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        calculateChartArea();
        
        // 检查鼠标是否在图表区域内
        if (chartArea_.contains(event->pos())) {
            // 开始拖拽
            isDragging_ = true;
            dragStartPos_ = event->pos();
            dragStartVisibleStart_ = visibleStart_;
            
            // 改变鼠标光标为抓取手型
            setCursor(Qt::ClosedHandCursor);
        }
    }
}

void KLineChartWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isDragging_) {
        // 结束拖拽
        isDragging_ = false;
        
        // 恢复鼠标光标
        setCursor(Qt::ArrowCursor);
    }
}

void KLineChartWidget::wheelEvent(QWheelEvent* event) {
    if (klineData_.isEmpty()) return;
    
    // 先计算图表区域
    calculateChartArea();
    
    // 获取鼠标位置
    QPointF mousePos = event->position();
    
    // 检查鼠标是否在图表区域内
    if (!chartArea_.contains(mousePos)) {
        // 如果不在图表区域，使用默认缩放行为
        int delta = event->angleDelta().y();
        if (delta > 0) {
            zoomIn();
        } else {
            zoomOut();
        }
        return;
    }
    
    // 计算鼠标位置对应的数据索引（缩放中心点）
    double relativeX = mousePos.x() - chartArea_.left();
    double ratio = relativeX / chartArea_.width();
    int centerIndex = visibleStart_ + static_cast<int>(ratio * visibleCount_);
    centerIndex = qBound(visibleStart_, centerIndex, visibleStart_ + visibleCount_ - 1);
    
    // 计算缩放前后的比例
    int delta = event->angleDelta().y();
    double zoomFactor = 1.0;
    if (delta > 0) {
        // 放大：减少可见数量
        zoomFactor = 0.5;
    } else {
        // 缩小：增加可见数量
        zoomFactor = 2.0;
    }
    
    const QVector<StockKLine>& displayData = (klineType_ == Daily || klineType_ == Minute) ? klineData_ : aggregatedData_;
    int newVisibleCount = static_cast<int>(visibleCount_ * zoomFactor);
    newVisibleCount = qBound(10, newVisibleCount, displayData.size());
    
    // 如果数量没有变化，不进行缩放
    if (newVisibleCount == visibleCount_) {
        return;
    }
    
    // 计算新的起始索引，使中心点保持在鼠标位置
    // 缩放后，中心点应该仍然在鼠标位置
    int newVisibleStart = centerIndex - static_cast<int>(ratio * newVisibleCount);
    
    // 确保不超出数据范围
    if (newVisibleStart < 0) {
        newVisibleStart = 0;
    } else if (newVisibleStart + newVisibleCount > displayData.size()) {
        newVisibleStart = displayData.size() - newVisibleCount;
    }
    
    // 更新显示范围
    visibleStart_ = newVisibleStart;
    visibleCount_ = newVisibleCount;
    
    calculatePriceRange();
    update();
}

void KLineChartWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    calculateChartArea();
    update();
}

QString KLineChartWidget::formatPrice(double price) const {
    if (price >= 1000) {
        return QString::number(price, 'f', 2);
    } else if (price >= 1) {
        return QString::number(price, 'f', 2);
    } else {
        return QString::number(price, 'f', 3);
    }
}

QString KLineChartWidget::formatVolume(double volume) const {
    if (volume >= 100000000) {
        return QString::number(volume / 100000000.0, 'f', 2) + "亿";
    } else if (volume >= 10000) {
        return QString::number(volume / 10000.0, 'f', 2) + "万";
    } else {
        return QString::number(volume, 'f', 0);
    }
}

QString KLineChartWidget::formatTime(const QDateTime& time) const {
    // 分时图显示时间（HH:mm），其他显示日期（MM-dd）
    if (klineType_ == Minute) {
        return time.toString("HH:mm");
    }
    return time.toString("MM-dd");
}

