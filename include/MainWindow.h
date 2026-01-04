#pragma once

#include <QMainWindow>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSplitter>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QTextEdit>
#include <QToolBar>
#include <QLabel>
#include <QComboBox>
#include <QGroupBox>
#include <QTimer>
#include <QTextBrowser>
#include <QStringListModel>
#include <QMap>
#include <QPainter>
#include <QPixmap>
#ifdef QT_WEBENGINE_AVAILABLE
#include <QWebEngineView>
#endif
#include "StockAPIClient.h"
#include "StockDataFetcher.h"
#include "DatabaseManager.h"
#include "StockData.h"
#include "KLineChartWidget.h"
#include "SquareRootAnalysis.h"
#include "GravityModelAnalysis.h"
#include "PriceImpactAnalysis.h"
#include "CandlestickPatternAnalysis.h"
#include "StockSearchModel.h"

// Forward declaration
struct SquareRootAnalysisResult;
struct GravityModelAnalysisResult;
struct PriceImpactAnalysisResult;
struct CandlestickPatternAnalysisResult;
class QTableView;
class TechnicalIndicators;
class TradingStrategies;
class MLPredictor;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onSearchTextChanged(const QString& text);
    void onSearchItemSelected(const QString& text);
    void performSearch(const QString& keyword);
    void onStockSelected(QListWidgetItem *item);
    void onRefreshDataClicked();
    void onAnalyzeDataClicked();
    void onAnalyzeMethodClicked(const QString& method);
    void setKLineTypeForCurrentTab(KLineChartWidget::KLineType type);
    void onSearchCompleted(const QVector<StockInfo>& results);
    void onStockDataReady(const QString& stockCode, const StockData& data);
    void onKLineDataReady(const QString& stockCode, const QVector<StockKLine>& klineData);
    void onMinuteDataReady(const QString& stockCode, const QVector<StockKLine>& minuteData);
    void onDataUpdated(const QString& stockCode);
    void onFetchError(const QString& errorMessage);
    void createWebTab();
    void onTabCloseRequested(int index);
    void onCurrentTabChanged(int index);

private:
    void setupUI();
    void setupToolbar();
    void setupLeftPanel();
    void setupRightPanel();
    void setupStatusBar();
    void initializeComponents();
    void loadStockList();
    void updateStockDataDisplay(const QString &stockCode);
    void displayKLineData(const QVector<StockKLine>& klineData);
    void addStockToList(const StockInfo& stock);
    void addStockToListOnly(const StockInfo& stock);
    void addStockToDatabaseAndList(const StockInfo& stock);
    void addSelectedStocksToList(const QVector<StockInfo>& stocks);
    void createStockItemWidget(QListWidgetItem *item, const StockInfo& stock, const QString& displayText);
    void enableIncrementalDataUpdate(const QString& stockCode);
    void disableIncrementalDataUpdate(const QString& stockCode);

    // 辅助函数
    QString normalizeStockCode(const QString& code) const;
    void createStockTab(const QString& stockCode, const QString& stockName);
    QString getMarketInfoHtml();
    QString generateIndicatorSummary(const QString& title, const QString& stockCode) const;

    // UI Components
    QWidget *centralWidget;
    QVBoxLayout *mainLayout;

    // Toolbar
    QToolBar *toolbar;
    QLineEdit *searchLineEdit;
    QCompleter *searchCompleter;
    QTableView *searchTableView;
    StockSearchModel *searchModel;
    QStringListModel *searchCompleterModel;
    // Note: refreshButton and analyzeButton removed - buttons are now in each Tab's toolbar

    // Main splitter
    QSplitter *mainSplitter;

    // Left panel
    QWidget *leftPanel;
    QVBoxLayout *leftLayout;
    QSplitter *leftSplitter;

    // Left panel - Stock list (top of splitter)
    QListWidget *stockListWidget;

    // Left panel - Stock data (bottom of splitter)
    QTableWidget *stockDataTable;
    
    // Status bar
    QStatusBar *statusBar;
    QLabel *statusMarketInfo;

    // Right panel - Tab widget for multiple stocks
    QTabWidget *stockTabWidget;
    
    // Core components
    StockAPIClient* apiClient_;
    StockDataFetcher* dataFetcher_;
    DatabaseManager* dbManager_;
    SquareRootAnalysis* analysisEngine_;
    GravityModelAnalysis* gravityAnalysisEngine_;
    PriceImpactAnalysis* priceImpactAnalysisEngine_;
    CandlestickPatternAnalysis* candlestickPatternAnalysisEngine_;
    TechnicalIndicators* technicalIndicators_;
    TradingStrategies* tradingStrategies_;
    MLPredictor* mlPredictor_;
    
    // Current data
    QString currentStockCode_;
    StockData currentStockData_;
    
    // Search timer for auto-complete
    QTimer* searchTimer_;
    
    // Timers for incremental data update of persistent stocks
    QMap<QString, QTimer*> stockUpdateTimers_;
};
