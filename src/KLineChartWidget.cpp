#include "KLineChartWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QDebug>
#include <algorithm>
#include <cmath>

KLineChartWidget::KLineChartWidget(QWidget *parent)
    : QWidget(parent)
    , visibleStart_(0)
    , visibleCount_(100)  // 默认显示100条K线
    , minPrice_(0.0)
    , maxPrice_(0.0)
    , priceRange_(0.0)
    , showCrosshair_(false)
    , hoveredIndex_(-1)
    , backgroundColor_(QColor(20, 20, 20))
    , gridColor_(QColor(60, 60, 60))
    , upColor_(QColor(255, 80, 80))      // 红色（上涨）
    , downColor_(QColor(80, 255, 80))   // 绿色（下跌）
    , textColor_(QColor(200, 200, 200))
{
    setMouseTracking(true);
    setMinimumSize(400, 300);
}

KLineChartWidget::~KLineChartWidget() {
}

void KLineChartWidget::setKLineData(const QVector<StockKLine>& data) {
    klineData_ = data;
    calculatePriceRange();

    // 如果数据量不超过默认可见数量，显示全部数据
    if (klineData_.size() <= 100) {  // 100是默认的visibleCount_
        visibleStart_ = 0;
        visibleCount_ = klineData_.size();
    } else {
        // 数据量很大时，显示最近的部分，但允许用户滚动查看更多
        visibleStart_ = qMax(0, klineData_.size() - 100);
        visibleCount_ = 100;
    }

    update();
}

void KLineChartWidget::clearData() {
    klineData_.clear();
    visibleStart_ = 0;
    visibleCount_ = 0;
    hoveredIndex_ = -1;
    update();
}

void KLineChartWidget::setVisibleRange(int startIndex, int count) {
    if (klineData_.isEmpty()) return;
    
    visibleStart_ = qBound(0, startIndex, klineData_.size() - 1);
    visibleCount_ = qBound(1, count, klineData_.size() - visibleStart_);
    
    calculatePriceRange();
    update();
}

void KLineChartWidget::zoomIn() {
    if (visibleCount_ > 10) {
        visibleCount_ = qMax(10, visibleCount_ / 2);
        if (visibleStart_ + visibleCount_ > klineData_.size()) {
            visibleStart_ = klineData_.size() - visibleCount_;
        }
        calculatePriceRange();
        update();
    }
}

void KLineChartWidget::zoomOut() {
    if (visibleCount_ < klineData_.size()) {
        visibleCount_ = qMin(klineData_.size(), visibleCount_ * 2);
        if (visibleStart_ + visibleCount_ > klineData_.size()) {
            visibleStart_ = klineData_.size() - visibleCount_;
        }
        calculatePriceRange();
        update();
    }
}

void KLineChartWidget::resetZoom() {
    if (klineData_.isEmpty()) return;
    
    visibleCount_ = qMin(50, klineData_.size());
    visibleStart_ = qMax(0, klineData_.size() - visibleCount_);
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
    return klineData_.size();
}

void KLineChartWidget::calculatePriceRange() {
    if (klineData_.isEmpty() || visibleCount_ == 0) {
        minPrice_ = 0.0;
        maxPrice_ = 0.0;
        priceRange_ = 0.0;
        return;
    }
    
    int endIndex = qMin(visibleStart_ + visibleCount_, klineData_.size());
    minPrice_ = std::numeric_limits<double>::max();
    maxPrice_ = 0.0;
    
    for (int i = visibleStart_; i < endIndex; ++i) {
        const StockKLine& kline = klineData_[i];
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
    
    if (klineData_.isEmpty() || visibleCount_ == 0) {
        painter.setPen(textColor_);
        painter.drawText(rect(), Qt::AlignCenter, "暂无数据");
        return;
    }
    
    calculateChartArea();
    
    // 绘制网格
    drawGrid(painter);
    
    // 绘制K线和成交量
    int endIndex = qMin(visibleStart_ + visibleCount_, klineData_.size());
    for (int i = visibleStart_; i < endIndex; ++i) {
        const StockKLine& kline = klineData_[i];
        drawKLine(painter, kline, i);
        drawVolume(painter, kline, i);
    }
    
    // 绘制十字线
    if (showCrosshair_ && hoveredIndex_ >= 0 && hoveredIndex_ < klineData_.size()) {
        drawCrosshair(painter);
    }
}

void KLineChartWidget::drawGrid(QPainter& painter) {
    painter.setPen(QPen(gridColor_, 1, Qt::DashLine));
    
    // 水平网格线（价格）
    int gridLines = 5;
    for (int i = 0; i <= gridLines; ++i) {
        double price = maxPrice_ - (priceRange_ * i / gridLines);
        double y = chartArea_.top() + (chartArea_.height() * i / gridLines);
        
        // 价格标签
        painter.setPen(textColor_);
        painter.drawText(priceArea_, Qt::AlignRight | Qt::AlignVCenter, formatPrice(price));
        
        // 网格线
        painter.setPen(QPen(gridColor_, 1, Qt::DashLine));
        painter.drawLine(chartArea_.left(), y, chartArea_.right(), y);
    }
    
    // 垂直网格线（时间）
    if (visibleCount_ > 0) {
        int gridLines = qMin(5, visibleCount_);
        for (int i = 0; i <= gridLines; ++i) {
            int index = visibleStart_ + (visibleCount_ * i / gridLines);
            if (index >= klineData_.size()) continue;
            
            double x = chartArea_.left() + (chartArea_.width() * i / gridLines);
            
            // 时间标签
            painter.setPen(textColor_);
            QString timeStr = formatTime(klineData_[index].dateTime);
            painter.drawText(x - 30, timeArea_.top(), 60, timeArea_.height(),
                           Qt::AlignCenter, timeStr);
            
            // 网格线
            painter.setPen(QPen(gridColor_, 1, Qt::DashLine));
            painter.drawLine(x, chartArea_.top(), x, chartArea_.bottom() + volumeArea_.height());
        }
    }
}

void KLineChartWidget::drawKLine(QPainter& painter, const StockKLine& kline, int index) {
    if (priceRange_ == 0.0) return;
    
    int relativeIndex = index - visibleStart_;
    double x = chartArea_.left() + (chartArea_.width() * relativeIndex / visibleCount_);
    double candleWidth = chartArea_.width() / visibleCount_ * 0.8;
    double halfWidth = candleWidth / 2.0;
    
    // 判断涨跌
    bool isUp = kline.close >= kline.open;
    QColor color = isUp ? upColor_ : downColor_;
    
    // 计算价格坐标
    double openY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.open) / priceRange_;
    double closeY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.close) / priceRange_;
    double highY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.high) / priceRange_;
    double lowY = chartArea_.top() + chartArea_.height() * (maxPrice_ - kline.low) / priceRange_;
    
    painter.setPen(QPen(color, 1));
    
    // 绘制上下影线
    painter.drawLine(x, highY, x, lowY);
    
    // 绘制实体
    double topY = qMin(openY, closeY);
    double bottomY = qMax(openY, closeY);
    double bodyHeight = qMax(1.0, bottomY - topY);
    
    if (isUp) {
        painter.setBrush(QBrush(color));
    } else {
        painter.setBrush(QBrush(color));
    }
    
    painter.drawRect(QRectF(x - halfWidth, topY, candleWidth, bodyHeight));
}

void KLineChartWidget::drawVolume(QPainter& painter, const StockKLine& kline, int index) {
    if (klineData_.isEmpty()) return;
    
    // 计算最大成交量
    double maxVolume = 0.0;
    int endIndex = qMin(visibleStart_ + visibleCount_, klineData_.size());
    for (int i = visibleStart_; i < endIndex; ++i) {
        maxVolume = qMax(maxVolume, klineData_[i].volume);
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

void KLineChartWidget::drawCrosshair(QPainter& painter) {
    if (hoveredIndex_ < 0 || hoveredIndex_ >= klineData_.size()) return;
    
    const StockKLine& kline = klineData_[hoveredIndex_];
    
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
    
    int index = pointToIndex(mousePos_);
    if (index >= 0 && index < klineData_.size()) {
        hoveredIndex_ = index;
        showCrosshair_ = true;
        update();
        
        // 发送信号
        const StockKLine& kline = klineData_[index];
        emit klineHovered(kline, QPointF(kline.close, kline.volume));
    } else {
        showCrosshair_ = false;
        hoveredIndex_ = -1;
        update();
    }
}

void KLineChartWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        // 可以添加点击交互
    }
}

void KLineChartWidget::wheelEvent(QWheelEvent* event) {
    if (klineData_.isEmpty()) return;
    
    int delta = event->angleDelta().y();
    if (delta > 0) {
        zoomIn();
    } else {
        zoomOut();
    }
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
    return time.toString("MM-dd");
}

