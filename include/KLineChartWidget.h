#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QPointF>
#include <QRectF>
#include <QVector>
#include <QDateTime>
#include "StockData.h"

class KLineChartWidget : public QWidget {
    Q_OBJECT

public:
    // K线类型枚举
    enum KLineType {
        Minute,      // 分时图
        Daily,       // 日K
        FiveDay,     // 5日K
        Yearly       // 年K
    };

    explicit KLineChartWidget(QWidget *parent = nullptr);
    ~KLineChartWidget();

    // 设置K线数据
    void setKLineData(const QVector<StockKLine>& data);
    void clearData();

    // 设置K线类型
    void setKLineType(KLineType type);
    KLineType getKLineType() const { return klineType_; }

    // 设置显示范围
    void setVisibleRange(int startIndex, int count);
    void zoomIn();
    void zoomOut();
    void resetZoom();

    // 获取当前显示的数据范围
    int getVisibleStart() const;
    int getVisibleCount() const;
    int getTotalCount() const;
    
    // 设置K线样式
    void setHollowUpCandle(bool hollow);  // 设置是否使用空心阳线
    bool isHollowUpCandle() const;

signals:
    // 鼠标移动时发送当前K线信息
    void klineHovered(const StockKLine& kline, const QPointF& price);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    // 数据
    QVector<StockKLine> klineData_;
    QVector<StockKLine> aggregatedData_;  // 聚合后的数据（用于5日K、年K等）
    
    // K线类型
    KLineType klineType_;
    
    // 显示范围
    int visibleStart_;
    int visibleCount_;
    
    // 绘图区域
    QRectF chartArea_;
    QRectF priceArea_;
    QRectF volumeArea_;
    QRectF timeArea_;
    
    // 价格范围
    double minPrice_;
    double maxPrice_;
    double priceRange_;
    
    // 鼠标交互
    QPointF mousePos_;
    bool showCrosshair_;
    int hoveredIndex_;
    bool isDragging_;
    QPointF dragStartPos_;
    int dragStartVisibleStart_;
    
    // 样式
    QColor backgroundColor_;
    QColor gridColor_;
    QColor upColor_;      // 上涨颜色（红色/阳线）
    QColor downColor_;    // 下跌颜色（绿色/阴线）
    QColor textColor_;
    bool hollowUpCandle_; // 是否使用空心阳线（传统风格）
    
    // 辅助方法
    void calculatePriceRange();
    void calculateChartArea();
    void aggregateKLineData();  // 聚合K线数据（用于5日K、年K等）
    QPointF priceToPoint(const StockKLine& kline, int index) const;
    QPointF volumeToPoint(const StockKLine& kline, int index) const;
    int pointToIndex(const QPointF& point) const;
    void drawGrid(QPainter& painter);
    void drawKLine(QPainter& painter, const StockKLine& kline, int index);
    void drawVolume(QPainter& painter, const StockKLine& kline, int index);
    void drawClosePriceLine(QPainter& painter);
    void drawCrosshair(QPainter& painter);
    void drawPriceLabel(QPainter& painter, double price, const QPointF& point);
    void drawTimeLabel(QPainter& painter, const QDateTime& time, const QPointF& point);
    
    // 格式化
    QString formatPrice(double price) const;
    QString formatVolume(double volume) const;
    QString formatTime(const QDateTime& time) const;
};

