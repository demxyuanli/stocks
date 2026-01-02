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
#include "StockAPIClient.h"
#include "StockDataFetcher.h"
#include "DatabaseManager.h"
#include "StockData.h"
#include "KLineChartWidget.h"
#include "SquareRootAnalysis.h"

// Forward declaration
struct SquareRootAnalysisResult;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onSearchButtonClicked();
    void onSearchTextChanged(const QString& text);
    void onSearchItemSelected(const QString& text);
    void onStockSelected(QListWidgetItem *item);
    void onRefreshDataClicked();
    void onAnalyzeDataClicked();
    void onSearchCompleted(const QVector<StockInfo>& results);
    void onStockDataReady(const QString& stockCode, const StockData& data);
    void onKLineDataReady(const QString& stockCode, const QVector<StockKLine>& klineData);
    void onDataUpdated(const QString& stockCode);
    void onFetchError(const QString& errorMessage);

private:
    void setupUI();
    void setupToolbar();
    void setupLeftPanel();
    void setupRightPanel();
    void initializeComponents();
    void loadStockList();
    void updateStockDataDisplay(const QString &stockCode);
    void displayKLineData(const QVector<StockKLine>& klineData);
    void addStockToList(const StockInfo& stock);

    // 辅助函数
    QString normalizeStockCode(const QString& code) const;

    // UI Components
    QWidget *centralWidget;
    QVBoxLayout *mainLayout;

    // Toolbar
    QToolBar *toolbar;
    QLineEdit *searchLineEdit;
    QCompleter *searchCompleter;
    QPushButton *searchButton;
    QPushButton *refreshButton;
    QPushButton *analyzeButton;

    // Main splitter
    QSplitter *mainSplitter;

    // Left panel
    QWidget *leftPanel;
    QVBoxLayout *leftLayout;
    QSplitter *leftSplitter;

    // Left panel - Stock list
    QGroupBox *stockListGroup;
    QListWidget *stockListWidget;

    // Left panel - Stock data
    QGroupBox *stockDataGroup;
    QTableWidget *stockDataTable;

    // Right panel
    QWidget *rightPanel;
    QVBoxLayout *rightLayout;
    QSplitter *rightSplitter;

    // Right panel - Chart area
    QGroupBox *chartGroup;
    KLineChartWidget *klineChartWidget;

    // Right panel - Analysis results
    QGroupBox *analysisGroup;
    QTextEdit *analysisTextEdit;
    
    // Core components
    StockAPIClient* apiClient_;
    StockDataFetcher* dataFetcher_;
    DatabaseManager* dbManager_;
    SquareRootAnalysis* analysisEngine_;
    
    // Current data
    QString currentStockCode_;
    StockData currentStockData_;
    
    // Search timer for auto-complete
    QTimer* searchTimer_;
};
