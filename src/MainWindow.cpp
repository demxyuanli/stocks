#include "MainWindow.h"
#include <QApplication>
#include <QScreen>
#include <QMessageBox>
#include <QCompleter>
#include <QStringListModel>
#include <QTableView>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QMenu>
#include <QAction>
#include <QLabel>
#include <QComboBox>
#include <QStatusBar>
#include <exception>
#include <algorithm>
#include "SquareRootAnalysis.h"
#include "GravityModelAnalysis.h"
#include "PriceImpactAnalysis.h"
#include "CandlestickPatternAnalysis.h"
#include "TechnicalIndicators.h"
#include "TradingStrategies.h"
#include "MLPredictor.h"
#include "SortableTableWidgetItem.h"
#include "AnalysisChartWidget.h"
#include <QSplitter>
#include <QToolBar>

MainWindow::MainWindow(QWidget *parent) 
    : QMainWindow(parent)
    , apiClient_(nullptr)
    , dataFetcher_(nullptr)
    , dbManager_(nullptr)
    , analysisEngine_(nullptr)
    , gravityAnalysisEngine_(nullptr)
    , priceImpactAnalysisEngine_(nullptr)
    , candlestickPatternAnalysisEngine_(nullptr)
    , currentStockCode_("")
{
    setWindowTitle("股票分析系统");
    setMinimumSize(1400, 900);  // 更大的默认窗口尺寸
    resize(1600, 1000);  // 默认窗口大小

    // Center window on screen
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        QRect screenGeometry = screen->availableGeometry();
        int x = (screenGeometry.width() - width()) / 2;
        int y = (screenGeometry.height() - height()) / 2;
        move(x, y);
    }

    initializeComponents();
    setupUI();
    loadStockList();
}

MainWindow::~MainWindow() {
    if (dataFetcher_) {
        delete dataFetcher_;
    }
    if (apiClient_) {
        delete apiClient_;
    }
}

void MainWindow::initializeComponents() {
    // Initialize database manager
    dbManager_ = DatabaseManager::instance();
    if (!dbManager_->connect()) {
        QMessageBox::warning(this, "数据库错误", 
                           QString("无法连接数据库: %1").arg(dbManager_->lastError()));
    }
    
    // Initialize API client
    apiClient_ = new StockAPIClient(this);
    apiClient_->setTimeout(5000);  // 5秒超时
    
    // Initialize data fetcher
    dataFetcher_ = new StockDataFetcher(this);
    dataFetcher_->setAPIClient(apiClient_);
    dataFetcher_->setDatabaseManager(dbManager_);
    dataFetcher_->setCacheExpiryDays(30);
    
    // Initialize analysis engines
    analysisEngine_ = new SquareRootAnalysis(this);
    gravityAnalysisEngine_ = new GravityModelAnalysis(this);
    priceImpactAnalysisEngine_ = new PriceImpactAnalysis(this);
    candlestickPatternAnalysisEngine_ = new CandlestickPatternAnalysis(this);
    technicalIndicators_ = new TechnicalIndicators(this);
    tradingStrategies_ = new TradingStrategies(this);
    mlPredictor_ = new MLPredictor(this);
    
    connect(analysisEngine_, &SquareRootAnalysis::analysisCompleted,
            this, [this](const SquareRootAnalysisResult& result) {
                // 更新当前活动Tab的分析结果
                int currentTabIndex = stockTabWidget->currentIndex();
                if (currentTabIndex >= 0) {
                    QWidget *currentTab = stockTabWidget->widget(currentTabIndex);
                    if (currentTab) {
                        QTextEdit *analysisEdit = currentTab->property("analysisEdit").value<QTextEdit*>();
                        if (analysisEdit) {
                            analysisEdit->setPlainText(result.summary);
                        }
                    }
                }

                // Save to database
                if (dbManager_) {
                    AnalysisResult dbResult;
                    dbResult.stockCode = result.stockCode;
                    dbResult.analysisDate = result.analysisTime.date();
                    dbResult.analysisTime = result.analysisTime;
                    dbResult.algorithm = "square_root";
                    dbResult.confidence = result.confidence;
                    dbResult.results = result.toJson();
                    dbResult.description = result.summary;
                    dbManager_->saveAnalysisResult(dbResult);
                }
            });
    
    connect(priceImpactAnalysisEngine_, &PriceImpactAnalysis::analysisCompleted,
            this, [this](const PriceImpactAnalysisResult& result) {
                // Update current active Tab analysis results
                int currentTabIndex = stockTabWidget->currentIndex();
                if (currentTabIndex >= 0) {
                    QWidget *currentTab = stockTabWidget->widget(currentTabIndex);
                    if (currentTab) {
                        QTextEdit *analysisEdit = currentTab->property("analysisEdit").value<QTextEdit*>();
                        if (analysisEdit) {
                            analysisEdit->setPlainText(result.summary);
                        }
                    }
                }

                // Save to database
                if (dbManager_) {
                    AnalysisResult dbResult;
                    dbResult.stockCode = result.stockCode;
                    dbResult.analysisDate = result.analysisTime.date();
                    dbResult.analysisTime = result.analysisTime;
                    dbResult.algorithm = "price_impact";
                    dbResult.confidence = result.confidence;
                    dbResult.results = result.toJson();
                    dbResult.description = result.summary;
                    dbManager_->saveAnalysisResult(dbResult);
                }
            });
    
    // Connect signals
    connect(dataFetcher_, &StockDataFetcher::searchCompleted,
            this, &MainWindow::onSearchCompleted);
    connect(dataFetcher_, &StockDataFetcher::stockDataReady,
            this, &MainWindow::onStockDataReady);
    connect(dataFetcher_, &StockDataFetcher::klineDataReady,
            this, &MainWindow::onKLineDataReady);
    connect(dataFetcher_, &StockDataFetcher::minuteDataReady,
            this, &MainWindow::onMinuteDataReady);
    connect(dataFetcher_, &StockDataFetcher::dataUpdated,
            this, &MainWindow::onDataUpdated);
    connect(dataFetcher_, &StockDataFetcher::errorOccurred,
            this, &MainWindow::onFetchError);
    
    // Search timer for auto-complete
    searchTimer_ = new QTimer(this);
    searchTimer_->setSingleShot(true);
    searchTimer_->setInterval(500);  // 500ms延迟
    connect(searchTimer_, &QTimer::timeout, this, [this]() {
        QString text = searchLineEdit->text().trimmed();
        if (text.length() >= 2) {
            performSearch(text);
        }
    });
}

void MainWindow::setupUI() {
    centralWidget = new QWidget;
    setCentralWidget(centralWidget);

    mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(2, 2, 2, 2);  // 更紧凑的边距
    mainLayout->setSpacing(2);  // 更紧凑的间距

    setupToolbar();

    // Main splitter for left/right panels
    mainSplitter = new QSplitter(Qt::Horizontal);
    mainSplitter->setChildrenCollapsible(false);
    mainSplitter->setHandleWidth(2);  // 更细的分隔条

    setupLeftPanel();
    setupRightPanel();

    mainSplitter->setStretchFactor(0, 2);  // Left panel: 20% (更紧凑)
    mainSplitter->setStretchFactor(1, 8);  // Right panel: 80%

    mainLayout->addWidget(mainSplitter);
    
    // 添加底部状态栏
    setupStatusBar();
}

void MainWindow::setupToolbar() {
    toolbar = addToolBar("主工具栏");
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(16, 16));  // 更小的图标
    toolbar->setContentsMargins(2, 2, 2, 2);  // 更紧凑的边距

    // Search components - 使用QLineEdit配合QCompleter以获得更好的控制
    searchLineEdit = new QLineEdit;
    searchLineEdit->setMinimumWidth(300);
    searchLineEdit->setPlaceholderText("输入股票代码或名称...");

    // 创建表格模型
    searchModel = new StockSearchModel(this);
    
    // 创建字符串列表模型用于completer匹配
    searchCompleterModel = new QStringListModel(this);

    // 创建表格视图作为completer的popup
    searchTableView = new QTableView;
    searchTableView->setModel(searchModel);
    searchTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    searchTableView->setSelectionMode(QAbstractItemView::NoSelection);  // 禁用行选择，使用复选框
    searchTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    // 允许复选框列可编辑
    searchTableView->setItemDelegateForColumn(0, nullptr);
    searchTableView->setShowGrid(true);
    searchTableView->verticalHeader()->setVisible(false);
    searchTableView->horizontalHeader()->setStretchLastSection(true);
    searchTableView->setColumnWidth(0, 30);   // 选择框列
    searchTableView->setColumnWidth(1, 100);  // 代码列
    searchTableView->setColumnWidth(2, 150);  // 名称列
    searchTableView->setColumnWidth(3, 60);   // 市场列
    searchTableView->setMinimumWidth(400);
    searchTableView->setMaximumHeight(300);
    searchTableView->setMinimumHeight(100);

    // 创建自动完成器
    searchCompleter = new QCompleter(this);
    searchCompleter->setModel(searchCompleterModel);  // 使用字符串列表模型进行匹配
    searchCompleter->setCaseSensitivity(Qt::CaseInsensitive);
    searchCompleter->setCompletionMode(QCompleter::PopupCompletion);
    searchCompleter->setFilterMode(Qt::MatchContains);
    searchCompleter->setMaxVisibleItems(10);
    searchCompleter->setPopup(searchTableView);  // 使用表格视图显示
    searchCompleter->setCompletionRole(Qt::DisplayRole);
    searchLineEdit->setCompleter(searchCompleter);
    
    // 监听completer的过滤变化，同步更新表格视图
    connect(searchCompleter, QOverload<const QString &>::of(&QCompleter::highlighted),
            this, [this](const QString& text) {
                // 当completer高亮某个项目时，确保表格视图显示对应的行
                int index = searchCompleterModel->stringList().indexOf(text);
                if (index >= 0 && index < searchModel->rowCount()) {
                    QModelIndex modelIndex = searchModel->index(index, 0);
                    searchTableView->scrollTo(modelIndex);
                }
            });

    // 双击表格行直接添加到列表（不保存到数据库）
    connect(searchTableView, &QTableView::doubleClicked, this, [this](const QModelIndex& index) {
        if (index.isValid() && index.column() > 0) {  // 不是复选框列
            StockInfo stock = searchModel->getStockAt(index.row());
            if (!stock.code.isEmpty()) {
                addStockToListOnly(stock);
                searchLineEdit->clear();
            }
        }
    });

    // 右键菜单：添加选中的股票
    searchTableView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(searchTableView, &QTableView::customContextMenuRequested, this, [this](const QPoint& pos) {
        QModelIndex index = searchTableView->indexAt(pos);
        if (!index.isValid()) {
            return;
        }

        QMenu menu(this);
        QAction *addAction = menu.addAction("添加到列表");
        QAction *addSelectedAction = menu.addAction("添加所有选中的股票");
        
        QVector<StockInfo> selectedStocks = searchModel->getSelectedStocks();
        addSelectedAction->setEnabled(selectedStocks.size() > 0);

        QAction *action = menu.exec(searchTableView->viewport()->mapToGlobal(pos));
        if (action == addAction) {
            StockInfo stock = searchModel->getStockAt(index.row());
            if (!stock.code.isEmpty()) {
                addStockToListOnly(stock);
            }
        } else if (action == addSelectedAction) {
            for (const StockInfo& stock : selectedStocks) {
                addStockToListOnly(stock);
            }
        }
    });

    connect(searchLineEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    connect(searchLineEdit, &QLineEdit::returnPressed, this, [this]() {
        // 回车键触发搜索
        QString text = searchLineEdit->text().trimmed();
        if (text.length() >= 2) {
            performSearch(text);
        }
    });
    connect(searchCompleter, QOverload<const QString &>::of(&QCompleter::activated),
            this, &MainWindow::onSearchItemSelected);

    toolbar->addWidget(new QLabel("搜索:"));
    searchLineEdit->setMinimumWidth(250);  // 更紧凑的搜索框
    searchLineEdit->setMaximumWidth(300);
    toolbar->addWidget(searchLineEdit);
    toolbar->addSeparator();

    // Helper function to create text-based icon
    auto createTextIcon = [](const QString& text) -> QIcon {
        QPixmap pixmap(24, 24);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setFont(QFont("Microsoft YaHei", 8, QFont::Bold));
        painter.setPen(QColor(64, 128, 255));
        painter.drawText(pixmap.rect(), Qt::AlignCenter, text);
        return QIcon(pixmap);
    };

    // Refresh button - use reload icon
    QPushButton *refreshButton = new QPushButton();
    refreshButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_BrowserReload));
    refreshButton->setToolTip("刷新数据");
    refreshButton->setMaximumSize(28, 28);
    refreshButton->setIconSize(QSize(20, 20));
    connect(refreshButton, &QPushButton::clicked, this, &MainWindow::onRefreshDataClicked);
    toolbar->addWidget(refreshButton);
    toolbar->addSeparator();

    // Analysis method buttons - use text icons
    QPushButton *squareRootBtn = new QPushButton();
    squareRootBtn->setIcon(createTextIcon("√"));
    squareRootBtn->setToolTip("平方根分析");
    squareRootBtn->setMaximumSize(28, 28);
    squareRootBtn->setIconSize(QSize(20, 20));

    QPushButton *gravityBtn = new QPushButton();
    gravityBtn->setIcon(createTextIcon("G"));
    gravityBtn->setToolTip("重力模型分析");
    gravityBtn->setMaximumSize(28, 28);
    gravityBtn->setIconSize(QSize(20, 20));

    QPushButton *priceImpactBtn = new QPushButton();
    priceImpactBtn->setIcon(createTextIcon("P"));
    priceImpactBtn->setToolTip("价格影响分析");
    priceImpactBtn->setMaximumSize(28, 28);
    priceImpactBtn->setIconSize(QSize(20, 20));

    QPushButton *candlestickBtn = new QPushButton();
    candlestickBtn->setIcon(createTextIcon("K"));
    candlestickBtn->setToolTip("K线模式分析");
    candlestickBtn->setMaximumSize(28, 28);
    candlestickBtn->setIconSize(QSize(20, 20));

    // Technical indicators - use text icons
    QPushButton *smaBtn = new QPushButton();
    smaBtn->setIcon(createTextIcon("MA"));
    smaBtn->setToolTip("SMA分析");
    smaBtn->setMaximumSize(28, 28);
    smaBtn->setIconSize(QSize(20, 20));

    QPushButton *emaBtn = new QPushButton();
    emaBtn->setIcon(createTextIcon("EMA"));
    emaBtn->setToolTip("EMA分析");
    emaBtn->setMaximumSize(28, 28);
    emaBtn->setIconSize(QSize(20, 20));

    QPushButton *rsiBtn = new QPushButton();
    rsiBtn->setIcon(createTextIcon("RSI"));
    rsiBtn->setToolTip("RSI分析");
    rsiBtn->setMaximumSize(28, 28);
    rsiBtn->setIconSize(QSize(20, 20));

    QPushButton *macdBtn = new QPushButton();
    macdBtn->setIcon(createTextIcon("MACD"));
    macdBtn->setToolTip("MACD分析");
    macdBtn->setMaximumSize(28, 28);
    macdBtn->setIconSize(QSize(20, 20));

    QPushButton *bollingerBtn = new QPushButton();
    bollingerBtn->setIcon(createTextIcon("BB"));
    bollingerBtn->setToolTip("布林带分析");
    bollingerBtn->setMaximumSize(28, 28);
    bollingerBtn->setIconSize(QSize(20, 20));

    QPushButton *vwapBtn = new QPushButton();
    vwapBtn->setIcon(createTextIcon("VWAP"));
    vwapBtn->setToolTip("VWAP分析");
    vwapBtn->setMaximumSize(28, 28);
    vwapBtn->setIconSize(QSize(20, 20));

    QPushButton *momentumIndBtn = new QPushButton();
    momentumIndBtn->setIcon(createTextIcon("MT"));
    momentumIndBtn->setToolTip("动量指标分析");
    momentumIndBtn->setMaximumSize(28, 28);
    momentumIndBtn->setIconSize(QSize(20, 20));

    // Trading strategies - use text icons
    QPushButton *trendFollowingBtn = new QPushButton();
    trendFollowingBtn->setIcon(createTextIcon("TF"));
    trendFollowingBtn->setToolTip("趋势跟随策略");
    trendFollowingBtn->setMaximumSize(28, 28);
    trendFollowingBtn->setIconSize(QSize(20, 20));

    QPushButton *meanReversionBtn = new QPushButton();
    meanReversionBtn->setIcon(createTextIcon("MR"));
    meanReversionBtn->setToolTip("均值回归策略");
    meanReversionBtn->setMaximumSize(28, 28);
    meanReversionBtn->setIconSize(QSize(20, 20));

    QPushButton *momentumBtn = new QPushButton();
    momentumBtn->setIcon(createTextIcon("MS"));
    momentumBtn->setToolTip("动量交易策略");
    momentumBtn->setMaximumSize(28, 28);
    momentumBtn->setIconSize(QSize(20, 20));

    // ML predictions - use text icons
    QPushButton *linearRegressionBtn = new QPushButton();
    linearRegressionBtn->setIcon(createTextIcon("LR"));
    linearRegressionBtn->setToolTip("线性回归预测");
    linearRegressionBtn->setMaximumSize(28, 28);
    linearRegressionBtn->setIconSize(QSize(20, 20));

    QPushButton *movingAverageBtn = new QPushButton();
    movingAverageBtn->setIcon(createTextIcon("MA"));
    movingAverageBtn->setToolTip("移动平均预测");
    movingAverageBtn->setMaximumSize(28, 28);
    movingAverageBtn->setIconSize(QSize(20, 20));
    
    // Connect analysis buttons
    connect(squareRootBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("square_root"); });
    connect(gravityBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("gravity"); });
    connect(priceImpactBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("price_impact"); });
    connect(candlestickBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("candlestick"); });
    // Technical indicators
    connect(smaBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("sma"); });
    connect(emaBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("ema"); });
    connect(rsiBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("rsi"); });
    connect(macdBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("macd"); });
    connect(bollingerBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("bollinger"); });
    connect(vwapBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("vwap"); });
    connect(momentumIndBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("momentum_indicator"); });
    // Trading strategies
    connect(trendFollowingBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("trend_following"); });
    connect(meanReversionBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("mean_reversion"); });
    connect(momentumBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("momentum"); });
    // ML predictions
    connect(linearRegressionBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("linear_regression"); });
    connect(movingAverageBtn, &QPushButton::clicked, this, [this]() { onAnalyzeMethodClicked("moving_average"); });
    
    toolbar->addWidget(squareRootBtn);
    toolbar->addWidget(gravityBtn);
    toolbar->addWidget(priceImpactBtn);
    toolbar->addWidget(candlestickBtn);
    toolbar->addWidget(smaBtn);
    toolbar->addWidget(emaBtn);
    toolbar->addWidget(rsiBtn);
    toolbar->addWidget(macdBtn);
    toolbar->addWidget(bollingerBtn);
    toolbar->addWidget(vwapBtn);
    toolbar->addWidget(momentumIndBtn);
    toolbar->addWidget(trendFollowingBtn);
    toolbar->addWidget(meanReversionBtn);
    toolbar->addWidget(momentumBtn);
    toolbar->addWidget(linearRegressionBtn);
    toolbar->addWidget(movingAverageBtn);
}

void MainWindow::setupLeftPanel() {
    leftPanel = new QWidget;
    leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(2, 2, 2, 2);  // 更紧凑的边距
    leftLayout->setSpacing(2);  // 更紧凑的间距

    // 使用上下分栏布局，股票列表在上，数据表在下
    leftSplitter = new QSplitter(Qt::Vertical);
    leftSplitter->setChildrenCollapsible(false);
    leftSplitter->setHandleWidth(2);  // 更细的分隔条

    // Stock list - 上方
    stockListWidget = new QListWidget;
    stockListWidget->setFont(QFont("Microsoft YaHei", 9));  // 更小的字体
    stockListWidget->setSpacing(1);  // 更紧凑的列表项间距
    connect(stockListWidget, &QListWidget::itemClicked, this, &MainWindow::onStockSelected);
    leftSplitter->addWidget(stockListWidget);

    // Stock data table - 下方
    stockDataTable = new QTableWidget;
    stockDataTable->setColumnCount(6);
    stockDataTable->setHorizontalHeaderLabels({"日期", "开盘", "最高", "最低", "收盘", "成交量"});
    stockDataTable->horizontalHeader()->setStretchLastSection(true);
    stockDataTable->setAlternatingRowColors(true);
    stockDataTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    stockDataTable->setSortingEnabled(true);
    stockDataTable->setFont(QFont("Microsoft YaHei", 9));  // 更小的字体
    stockDataTable->verticalHeader()->setDefaultSectionSize(22);  // 更小的行高
    stockDataTable->horizontalHeader()->setDefaultSectionSize(80);  // 设置默认列宽
    stockDataTable->setShowGrid(true);  // 显示网格线
    stockDataTable->setGridStyle(Qt::SolidLine);
    leftSplitter->addWidget(stockDataTable);

    // 设置分栏比例：股票列表占40%，数据表占60%
    leftSplitter->setStretchFactor(0, 2);  // Stock list (40%)
    leftSplitter->setStretchFactor(1, 3);  // Stock data (60%)

    leftLayout->addWidget(leftSplitter);
    mainSplitter->addWidget(leftPanel);
}

void MainWindow::setupRightPanel() {
    // 使用TabWidget替代分栏布局
    stockTabWidget = new QTabWidget;
    stockTabWidget->setTabsClosable(true);
    stockTabWidget->setMovable(true);

    connect(stockTabWidget, &QTabWidget::tabCloseRequested, this, &MainWindow::onTabCloseRequested);
    connect(stockTabWidget, &QTabWidget::currentChanged, this, &MainWindow::onCurrentTabChanged);

    // 创建默认的股市网页Tab
    createWebTab();

    mainSplitter->addWidget(stockTabWidget);
}

void MainWindow::onSearchItemSelected(const QString& text) {
    // 从表格模型中查找对应的股票
    // text格式应该是 "代码 - 名称"
    QStringList parts = text.split(" - ");
    if (parts.size() < 2) {
        return;
    }
    
    QString stockCode = parts[0].trimmed();
    qDebug() << "Search item selected:" << text << "code:" << stockCode;

    if (!stockCode.isEmpty()) {
        // 从搜索结果中查找股票信息
        StockInfo stockInfo;
        for (int i = 0; i < searchModel->rowCount(); ++i) {
            StockInfo stock = searchModel->getStockAt(i);
            if (stock.code == stockCode) {
                stockInfo = stock;
                break;
            }
        }

        // 如果搜索结果中没有，构造股票信息
        if (stockInfo.code.isEmpty()) {
            stockInfo.code = stockCode;
            stockInfo.name = parts[1].trimmed();
            stockInfo.market = stockCode.startsWith("6") || stockCode.startsWith("688") ? "SH" : "SZ";
            stockInfo.type = "stock";
        }

        // 只添加到列表，不保存到数据库（显示加号按钮）
        addStockToListOnly(stockInfo);
        searchLineEdit->clear();  // 清空搜索框
    }
}


void MainWindow::onSearchTextChanged(const QString& text) {
    // 自动完成：延迟搜索
    if (text.length() >= 2) {
        searchTimer_->start();
    } else {
        searchTimer_->stop();
        // 清空搜索结果
        searchModel->setStocks(QVector<StockInfo>());
        searchCompleterModel->setStringList(QStringList());
    }
}

void MainWindow::performSearch(const QString& keyword) {
    // 优先从本地数据库搜索
    if (dbManager_) {
        QVector<StockInfo> localResults = dbManager_->searchStocks(keyword, 20);
        if (!localResults.isEmpty()) {
            // 使用本地结果更新自动完成
            onSearchCompleted(localResults);
            return;
        }
    }

    // 如果本地没有结果，使用API搜索
    if (dataFetcher_) {
        dataFetcher_->searchStock(keyword);
    }
}

void MainWindow::onSearchCompleted(const QVector<StockInfo>& results) {
    qDebug() << "onSearchCompleted called with" << results.size() << "results";
    
    // 更新表格模型
    searchModel->setStocks(results);

    // 更新字符串列表模型用于completer匹配（格式：代码 - 名称）
    QStringList completions;
    for (const StockInfo& info : results) {
        QString displayText = QString("%1 - %2").arg(info.code, info.name);
        completions.append(displayText);
    }
    searchCompleterModel->setStringList(completions);

    // 调整表格视图大小以适应内容
    int rowCount = results.size();
    if (rowCount > 0) {
        int rowHeight = searchTableView->rowHeight(0);
        if (rowHeight <= 0) {
            rowHeight = 25;  // 默认行高
        }
        int headerHeight = searchTableView->horizontalHeader()->height();
        int totalHeight = headerHeight + (rowCount * rowHeight) + 5;  // 5px padding
        searchTableView->setMaximumHeight(qMin(totalHeight, 300));
        searchTableView->resizeColumnsToContents();
    }

    qDebug() << "Search model updated with" << results.size() << "stocks";
    qDebug() << "Current search text:" << searchLineEdit->text();

    if (results.isEmpty()) {
        QMessageBox::information(this, "搜索结果", "未找到匹配的股票");
    } else {
        // 如果有搜索结果，手动触发自动完成显示
        QString currentText = searchLineEdit->text();
        if (!currentText.isEmpty()) {
            qDebug() << "Triggering completer popup for text:" << currentText;
            // 手动触发自动完成显示
            QTimer::singleShot(100, [this, currentText]() {
                if (searchLineEdit->text() == currentText) {
                    qDebug() << "Calling completer->complete()";
                    searchCompleter->complete();
                    // 确保表格视图可见
                    if (searchTableView->isVisible()) {
                        searchTableView->update();
                        searchTableView->repaint();
                    }
                }
            });
        }
    }
}

void MainWindow::onStockSelected(QListWidgetItem *item) {
    if (!item) return;

    QString stockCode = item->data(Qt::UserRole).toString();
    if (stockCode.isEmpty()) return;

    // 从数据库获取股票信息以获取正确的名称
    QString stockName = stockCode;
    if (dbManager_) {
        StockInfo stockInfo = dbManager_->getStockByCode(stockCode);
        if (!stockInfo.name.isEmpty()) {
            stockName = stockInfo.name;
        }
    }
    
    qDebug() << "Stock selected:" << stockCode << stockName;

    // 检查是否已经存在该股票的Tab
    for (int i = 0; i < stockTabWidget->count(); ++i) {
        QWidget *tab = stockTabWidget->widget(i);
        if (tab && tab->property("stockCode").toString() == stockCode) {
            // 已存在，切换到该Tab
            stockTabWidget->setCurrentIndex(i);
            currentStockCode_ = stockCode;
            // 刷新显示的数据
            updateStockDataDisplay(stockCode);
            return;
        }
    }

    // 创建新的Tab
    createStockTab(stockCode, stockName);
    
    currentStockCode_ = stockCode;

    // 先尝试从数据库立即加载并显示K线数据
    if (dbManager_) {
        // 使用0表示无限制，获取所有数据
        QVector<StockKLine> klineData = dbManager_->getKLineData(stockCode, QDateTime(), QDateTime(), 0);
        if (!klineData.isEmpty()) {
            qDebug() << "Loaded" << klineData.size() << "K-line records from database for immediate display";
            // 更新K线图
            QWidget *currentTab = stockTabWidget->widget(stockTabWidget->count() - 1);
            if (currentTab) {
                KLineChartWidget *klineWidget = currentTab->property("klineWidget").value<KLineChartWidget*>();
                if (klineWidget) {
                    klineWidget->setKLineData(klineData);
                }
            }
            // 更新数据表格
            displayKLineData(klineData);
        }
    }

    // 智能数据获取：根据数据库中是否有数据决定获取策略
    if (dataFetcher_ && dbManager_) {
        QDateTime lastKLineDate = dbManager_->getLastKLineDate(stockCode);
        
        if (!lastKLineDate.isValid()) {
            // 没有历史数据，获取尽可能多的历史数据
            // API最多支持500条记录（约2年），获取从2年前到现在的数据
            qDebug() << "No historical data found for" << stockCode << ", fetching all available history";
            QDate endDate = QDate::currentDate();
            QDate startDate = endDate.addYears(-2);  // 获取2年历史数据（API最大支持约500条）
            qDebug() << "Requesting all K-line data from" << startDate.toString() << "to" << endDate.toString();
            dataFetcher_->fetchKLineData(stockCode, startDate, endDate, FetchStrategy::APIOnly);
    } else {
            // 已有历史数据，只获取最近一年的数据，然后合并缺失的最新数据
            // mergeKLineData会自动处理重复，只添加缺失的数据
            qDebug() << "Historical data found for" << stockCode << ", last date:" << lastKLineDate.toString();
            QDate endDate = QDate::currentDate();
            QDate startDate = endDate.addYears(-1);  // 获取最近一年数据用于增量更新
            qDebug() << "Requesting recent K-line data from" << startDate.toString() << "to" << endDate.toString() << "for incremental update";
            // 使用APIFirst策略：总是从API获取最新数据，然后与数据库中的数据合并
            // 这样可以确保获取到最新的数据，即使缓存存在
            // onKLineDataReceived中的mergeKLineData会自动处理重复，只添加缺失的数据
            dataFetcher_->fetchKLineData(stockCode, startDate, endDate, FetchStrategy::APIFirst);
        }
    } else {
        if (!dataFetcher_) {
        qWarning() << "DataFetcher not available!";
    }
        if (!dbManager_) {
            qWarning() << "DatabaseManager not available!";
        }
    }
}

void MainWindow::onRefreshDataClicked() {
    // 获取当前活动Tab
    int currentTabIndex = stockTabWidget->currentIndex();
    if (currentTabIndex < 0) {
        QMessageBox::warning(this, "提示", "请先选择要刷新的股票Tab");
        return;
    }

    QWidget *currentTab = stockTabWidget->widget(currentTabIndex);
    if (!currentTab) {
        QMessageBox::warning(this, "错误", "Tab组件未找到");
        return;
    }

    QString stockCode = currentTab->property("stockCode").toString();
    if (stockCode.isEmpty()) {
        QMessageBox::warning(this, "错误", "无法获取股票代码");
        return;
    }

    if (!dataFetcher_) {
        QMessageBox::warning(this, "错误", "数据获取器未初始化");
        return;
    }

    dataFetcher_->refreshStockData(stockCode);
}

void MainWindow::onAnalyzeDataClicked() {
    // This method is kept for backward compatibility
    // Users should use toolbar buttons directly
}

QString MainWindow::generateIndicatorSummary(const QString& title, const QString& stockCode) const {
    QString summary = "<html><head><style>"
                     "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }"
                     "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }"
                     "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }"
                     "table { border-collapse: collapse; width: 100%; margin: 8px 0; }"
                     "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }"
                     "td { padding: 5px; border: 1px solid #444; }"
                     "tr:nth-child(even) { background: #252525; }"
                     ".positive { color: #ff4444; font-weight: bold; }"
                     ".negative { color: #44ff44; font-weight: bold; }"
                     ".neutral { color: #ffaa44; font-weight: bold; }"
                     ".highlight { color: #4a9eff; font-weight: bold; }"
                     ".info { color: #aaa; font-size: 8pt; }"
                     "</style></head><body>";

    summary += QString("<h1>%1</h1>").arg(title);
    summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
               .arg(stockCode)
               .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));

    return summary;
}

void MainWindow::onAnalyzeMethodClicked(const QString& method) {
    // 获取当前活动Tab
    int currentTabIndex = stockTabWidget->currentIndex();
    if (currentTabIndex < 0) {
        QMessageBox::warning(this, "提示", "请先选择要分析的股票Tab");
        return;
    }

    QWidget *currentTab = stockTabWidget->widget(currentTabIndex);
    if (!currentTab) {
        QMessageBox::warning(this, "错误", "Tab组件未找到");
        return;
    }

    // 获取分析Tab组件
    QTabWidget *analysisTabWidget = currentTab->property("analysisTabWidget").value<QTabWidget*>();
    if (!analysisTabWidget) {
        QMessageBox::warning(this, "错误", "分析Tab组件未找到");
        return;
    }

    if (!dbManager_) {
        QMessageBox::warning(this, "错误", "数据库未连接");
        return;
    }

    // Get current tab stock code
    QString stockCode = currentTab->property("stockCode").toString();
    if (stockCode.isEmpty()) {
        QMessageBox::warning(this, "错误", "无法获取股票代码");
        return;
    }

    // Get stock info
    StockInfo stockInfo = dbManager_->getStockByCode(stockCode);
    if (stockInfo.code.isEmpty()) {
        QMessageBox::warning(this, "错误", "找不到股票信息");
        return;
    }

    // Get K-line data
    QVector<StockKLine> klineData = dbManager_->getKLineData(stockCode);
    if (klineData.isEmpty()) {
        QMessageBox::warning(this, "错误", "没有找到K线数据，请先刷新数据");
        return;
    }

    // Sort K-line data by time (ascending) before analysis
    // This ensures analysis always uses chronological order regardless of table sorting
    std::sort(klineData.begin(), klineData.end(),
              [](const StockKLine& a, const StockKLine& b) {
                  return a.dateTime < b.dateTime;
              });

    // Create StockData object
    StockData stockData;
    stockData.setStockInfo(stockInfo);
    stockData.setKLineData(klineData);

    // Helper function to get or create analysis widget
    auto getOrCreateAnalysisWidget = [&](const QString& propertyName, const QString& widgetName, const QString& tabName) -> AnalysisResultWidget* {
        AnalysisResultWidget *widget = currentTab->property(propertyName.toUtf8().constData()).value<AnalysisResultWidget*>();
        if (!widget) {
            widget = new AnalysisResultWidget(widgetName);
            currentTab->setProperty(propertyName.toUtf8().constData(), QVariant::fromValue(widget));
            analysisTabWidget->addTab(widget, tabName);
        }
        return widget;
    };

    if (method == "square_root") {
        AnalysisResultWidget *squareRootWidget = getOrCreateAnalysisWidget("squareRootWidget", "平方根分析", "平方根分析");
        squareRootWidget->setTextContent("正在执行平方根分析...\n");
        analysisTabWidget->setCurrentWidget(squareRootWidget);
        
        SquareRootAnalysisResult squareResult = analysisEngine_->analyze(stockData, 30);
        squareRootWidget->setTextContent(squareResult.summary);
        squareRootWidget->getChartWidget()->displaySquareRootAnalysis(squareResult, klineData);
        
        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = squareResult.stockCode;
        dbResult.analysisDate = squareResult.analysisTime.date();
        dbResult.analysisTime = squareResult.analysisTime;
        dbResult.algorithm = "square_root";
        dbResult.confidence = squareResult.confidence;
        dbResult.results = squareResult.toJson();
        dbResult.description = squareResult.summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    if (method == "gravity") {
        AnalysisResultWidget *gravityWidget = getOrCreateAnalysisWidget("gravityWidget", "重力模型分析", "重力模型分析");
        gravityWidget->setTextContent("正在执行重力模型分析...\n");
        analysisTabWidget->setCurrentWidget(gravityWidget);
        
        GravityModelAnalysisResult gravityResult = gravityAnalysisEngine_->analyze(stockData, 30);
        gravityWidget->setTextContent(gravityResult.summary);
        gravityWidget->getChartWidget()->displayGravityModelAnalysis(gravityResult, klineData);
        
        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = gravityResult.stockCode;
        dbResult.analysisDate = gravityResult.analysisTime.date();
        dbResult.analysisTime = gravityResult.analysisTime;
        dbResult.algorithm = "gravity_model";
        dbResult.confidence = gravityResult.confidence;
        dbResult.results = gravityResult.toJson();
        dbResult.description = gravityResult.summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    if (method == "price_impact") {
        AnalysisResultWidget *priceImpactWidget = getOrCreateAnalysisWidget("priceImpactWidget", "价格影响分析", "价格影响分析");
        priceImpactWidget->setTextContent("正在执行价格影响分析...\n");
        analysisTabWidget->setCurrentWidget(priceImpactWidget);
        
        PriceImpactAnalysisResult impactResult = priceImpactAnalysisEngine_->analyze(stockData);
        priceImpactWidget->setTextContent(impactResult.summary);
        priceImpactWidget->getChartWidget()->displayPriceImpactAnalysis(impactResult);
        
        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = impactResult.stockCode;
        dbResult.analysisDate = impactResult.analysisTime.date();
        dbResult.analysisTime = impactResult.analysisTime;
        dbResult.algorithm = "price_impact";
        dbResult.confidence = impactResult.confidence;
        dbResult.results = impactResult.toJson();
        dbResult.description = impactResult.summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    if (method == "candlestick") {
        AnalysisResultWidget *candlestickWidget = getOrCreateAnalysisWidget("candlestickWidget", "K线模式分析", "K线模式分析");
        candlestickWidget->setTextContent("正在执行K线模式分析...\n");
        analysisTabWidget->setCurrentWidget(candlestickWidget);
        
        CandlestickPatternAnalysisResult patternResult = candlestickPatternAnalysisEngine_->analyze(stockData, 10);
        candlestickWidget->setTextContent(patternResult.summary);
        candlestickWidget->getChartWidget()->displayCandlestickPatternAnalysis(patternResult, klineData);
        
        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = patternResult.stockCode;
        dbResult.analysisDate = patternResult.analysisTime.date();
        dbResult.analysisTime = patternResult.analysisTime;
        dbResult.algorithm = "candlestick_pattern";
        dbResult.confidence = patternResult.confidence;
        dbResult.results = patternResult.toJson();
        dbResult.description = patternResult.summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // SMA Analysis
    if (method == "sma") {
        AnalysisResultWidget *smaWidget = getOrCreateAnalysisWidget("smaWidget", "SMA分析", "SMA");

        smaWidget->setTextContent("正在计算简单移动平均线...\n");
        analysisTabWidget->setCurrentWidget(smaWidget);

        // Calculate indicators
        QVector<IndicatorResult> sma5 = technicalIndicators_->calculateSMA(klineData, 5);
        QVector<IndicatorResult> sma20 = technicalIndicators_->calculateSMA(klineData, 20);
        QVector<IndicatorResult> sma50 = technicalIndicators_->calculateSMA(klineData, 50);
        QVector<IndicatorResult> sma200 = technicalIndicators_->calculateSMA(klineData, 200);

        // Convert to QPointF for chart display
        QVector<QPointF> sma5Points, sma20Points, sma50Points, sma200Points;
        for (int i = 0; i < sma5.size(); ++i) sma5Points.append(QPointF(i, sma5[i].value));
        for (int i = 0; i < sma20.size(); ++i) sma20Points.append(QPointF(i, sma20[i].value));
        for (int i = 0; i < sma50.size(); ++i) sma50Points.append(QPointF(i, sma50[i].value));
        for (int i = 0; i < sma200.size(); ++i) sma200Points.append(QPointF(i, sma200[i].value));

        // Display chart
        smaWidget->getChartWidget()->displaySMAChart(klineData, sma5Points, sma20Points, sma50Points, sma200Points);

        // Generate text summary
        QString summary = generateIndicatorSummary("SMA (简单移动平均线)", stockCode);
        summary += "<h2>简单移动平均线</h2>";
        summary += "<table><tr><th>周期</th><th>最新值</th><th>信号</th><th>说明</th></tr>";
        if (!sma5.isEmpty()) {
            summary += QString("<tr><td>SMA(5)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>短期趋势</td></tr>")
                       .arg(sma5.last().value, 0, 'f', 2)
                       .arg(sma5.last().signal);
        }
        if (!sma20.isEmpty()) {
            summary += QString("<tr><td>SMA(20)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>中期趋势</td></tr>")
                       .arg(sma20.last().value, 0, 'f', 2)
                       .arg(sma20.last().signal);
        }
        if (!sma50.isEmpty()) {
            summary += QString("<tr><td>SMA(50)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>长期趋势</td></tr>")
                       .arg(sma50.last().value, 0, 'f', 2)
                       .arg(sma50.last().signal);
        }
        if (!sma200.isEmpty()) {
            summary += QString("<tr><td>SMA(200)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>超长期趋势</td></tr>")
                       .arg(sma200.last().value, 0, 'f', 2)
                       .arg(sma200.last().signal);
        }
        summary += "</table>";
        summary += "<p class='info'>SMA反映价格的平均走势，越长周期越平滑。价格突破SMA可能产生交易信号。</p>";

        smaWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "sma";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // EMA Analysis
    if (method == "ema") {
        AnalysisResultWidget *emaWidget = getOrCreateAnalysisWidget("emaWidget", "EMA分析", "EMA");

        emaWidget->setTextContent("正在计算指数移动平均线...\n");
        analysisTabWidget->setCurrentWidget(emaWidget);

        // Calculate indicators
        QVector<IndicatorResult> ema12 = technicalIndicators_->calculateEMA(klineData, 12);
        QVector<IndicatorResult> ema26 = technicalIndicators_->calculateEMA(klineData, 26);
        QVector<IndicatorResult> ema50 = technicalIndicators_->calculateEMA(klineData, 50);

        // Convert to QPointF for chart display
        QVector<QPointF> ema12Points, ema26Points, ema50Points;
        for (int i = 0; i < ema12.size(); ++i) ema12Points.append(QPointF(i, ema12[i].value));
        for (int i = 0; i < ema26.size(); ++i) ema26Points.append(QPointF(i, ema26[i].value));
        for (int i = 0; i < ema50.size(); ++i) ema50Points.append(QPointF(i, ema50[i].value));

        // Display chart
        emaWidget->getChartWidget()->displayEMAChart(klineData, ema12Points, ema26Points, ema50Points);

        // Generate text summary
        QString summary = generateIndicatorSummary("EMA (指数移动平均线)", stockCode);
        summary += "<h2>指数移动平均线</h2>";
        summary += "<table><tr><th>周期</th><th>最新值</th><th>信号</th><th>说明</th></tr>";
        if (!ema12.isEmpty()) {
            summary += QString("<tr><td>EMA(12)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>短期趋势</td></tr>")
                       .arg(ema12.last().value, 0, 'f', 2)
                       .arg(ema12.last().signal);
        }
        if (!ema26.isEmpty()) {
            summary += QString("<tr><td>EMA(26)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>中期趋势</td></tr>")
                       .arg(ema26.last().value, 0, 'f', 2)
                       .arg(ema26.last().signal);
        }
        if (!ema50.isEmpty()) {
            summary += QString("<tr><td>EMA(50)</td><td><span class='highlight'>%1</span></td><td>%2</td><td>长期趋势</td></tr>")
                       .arg(ema50.last().value, 0, 'f', 2)
                       .arg(ema50.last().signal);
        }
        summary += "</table>";
        summary += "<p class='info'>EMA对近期价格变化更敏感，更能反映当前趋势。EMA交叉常用于交易信号。</p>";

        emaWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "ema";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // RSI Analysis
    if (method == "rsi") {
        AnalysisResultWidget *rsiWidget = getOrCreateAnalysisWidget("rsiWidget", "RSI分析", "RSI");

        rsiWidget->setTextContent("正在计算相对强弱指数...\n");
        analysisTabWidget->setCurrentWidget(rsiWidget);

        // Calculate indicators
        QVector<IndicatorResult> rsi = technicalIndicators_->calculateRSI(klineData, 14);

        // Convert to QPointF for chart display
        QVector<QPointF> rsiPoints;
        for (int i = 0; i < rsi.size(); ++i) rsiPoints.append(QPointF(i, rsi[i].value));

        // Display chart
        rsiWidget->getChartWidget()->displayRSIChart(klineData, rsiPoints);

        // Generate text summary
        QString summary = generateIndicatorSummary("RSI (相对强弱指数)", stockCode);
        if (!rsi.isEmpty()) {
            summary += "<h2>相对强弱指数</h2>";
            summary += "<table><tr><th>指标</th><th>数值</th><th>信号</th></tr>";
            QString rsiClass = rsi.last().value > 70 ? "positive" : (rsi.last().value < 30 ? "negative" : "neutral");
            summary += QString("<tr><td>RSI(14)</td><td><span class='%1'>%2</span></td><td>%3</td></tr>")
                       .arg(rsiClass)
                       .arg(rsi.last().value, 0, 'f', 2)
                       .arg(rsi.last().signal);
            summary += "</table>";
            summary += QString("<p class='info'>RSI > 70: 超买区域，建议卖出 | RSI < 30: 超卖区域，建议买入 | 30-70: 中性区域</p>");
        }

        rsiWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "rsi";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // MACD Analysis
    if (method == "macd") {
        AnalysisResultWidget *macdWidget = getOrCreateAnalysisWidget("macdWidget", "MACD分析", "MACD");

        macdWidget->setTextContent("正在计算MACD指标...\n");
        analysisTabWidget->setCurrentWidget(macdWidget);

        // Calculate indicators
        TechnicalIndicators::MACDResult macd = technicalIndicators_->calculateMACD(klineData);

        // Convert to QPointF for chart display
        QVector<QPointF> macdLinePoints, signalLinePoints, histogramPoints;
        for (int i = 0; i < macd.macdLine.size(); ++i) macdLinePoints.append(QPointF(i, macd.macdLine[i].value));
        for (int i = 0; i < macd.signalLine.size(); ++i) signalLinePoints.append(QPointF(i, macd.signalLine[i].value));
        for (int i = 0; i < macd.histogram.size(); ++i) histogramPoints.append(QPointF(i, macd.histogram[i].value));

        // Display chart
        macdWidget->getChartWidget()->displayMACDChart(klineData, macdLinePoints, signalLinePoints, histogramPoints);

        // Generate text summary
        QString summary = generateIndicatorSummary("MACD (移动平均收敛散度)", stockCode);

        if (!macd.macdLine.isEmpty() && !macd.signalLine.isEmpty()) {
            summary += "<h2>MACD指标</h2>";
            summary += "<table><tr><th>指标</th><th>数值</th><th>信号</th></tr>";
            summary += QString("<tr><td>MACD线</td><td><span class='highlight'>%1</span></td><td>%2</td></tr>")
                       .arg(macd.macdLine.last().value, 0, 'f', 4)
                       .arg(macd.macdLine.last().signal);
            summary += QString("<tr><td>信号线</td><td><span class='highlight'>%1</span></td><td>%2</td></tr>")
                       .arg(macd.signalLine.last().value, 0, 'f', 4)
                       .arg(macd.signalLine.last().signal);
            if (!macd.histogram.isEmpty()) {
                QString histClass = macd.histogram.last().value > 0 ? "positive" : "negative";
                summary += QString("<tr><td>柱状图</td><td><span class='%1'>%2</span></td><td>%3</td></tr>")
                           .arg(histClass)
                           .arg(macd.histogram.last().value, 0, 'f', 4)
                           .arg(macd.histogram.last().signal);
            }
            summary += "</table>";
            summary += "<p class='info'>MACD金叉（MACD上穿信号线）：买入信号 | MACD死叉（MACD下穿信号线）：卖出信号</p>";
        }

        macdWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "macd";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // Bollinger Bands Analysis
    if (method == "bollinger") {
        AnalysisResultWidget *bollingerWidget = getOrCreateAnalysisWidget("bollingerWidget", "布林带分析", "布林带");

        bollingerWidget->setTextContent("正在计算布林带...\n");
        analysisTabWidget->setCurrentWidget(bollingerWidget);

        // Calculate indicators
        TechnicalIndicators::BollingerBandsResult bb = technicalIndicators_->calculateBollingerBands(klineData);

        // Convert to QPointF for chart display
        QVector<QPointF> upperBandPoints, middleBandPoints, lowerBandPoints;
        for (int i = 0; i < bb.upperBand.size(); ++i) upperBandPoints.append(QPointF(i, bb.upperBand[i].value));
        for (int i = 0; i < bb.middleBand.size(); ++i) middleBandPoints.append(QPointF(i, bb.middleBand[i].value));
        for (int i = 0; i < bb.lowerBand.size(); ++i) lowerBandPoints.append(QPointF(i, bb.lowerBand[i].value));

        // Display chart
        bollingerWidget->getChartWidget()->displayBollingerBandsChart(klineData, upperBandPoints, middleBandPoints, lowerBandPoints);

        // Generate text summary
        QString summary = generateIndicatorSummary("布林带 (Bollinger Bands)", stockCode);

        if (!bb.upperBand.isEmpty() && !bb.middleBand.isEmpty() && !bb.lowerBand.isEmpty()) {
            summary += "<h2>布林带指标</h2>";
            summary += "<table><tr><th>指标</th><th>数值</th><th>说明</th></tr>";
            if (!bb.upperBand.isEmpty()) {
                summary += QString("<tr><td>上轨</td><td><span class='positive'>%1</span></td><td>压力位</td></tr>")
                           .arg(bb.upperBand.last().value, 0, 'f', 2);
            }
            if (!bb.middleBand.isEmpty()) {
                summary += QString("<tr><td>中轨(SMA)</td><td><span class='highlight'>%1</span></td><td>趋势线</td></tr>")
                           .arg(bb.middleBand.last().value, 0, 'f', 2);
            }
            if (!bb.lowerBand.isEmpty()) {
                summary += QString("<tr><td>下轨</td><td><span class='negative'>%1</span></td><td>支撑位</td></tr>")
                           .arg(bb.lowerBand.last().value, 0, 'f', 2);
            }
            summary += "</table>";
            summary += "<p class='info'>价格突破上轨：超买信号 | 价格跌破下轨：超卖信号 | 中轨代表趋势方向</p>";
        }

        bollingerWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "bollinger";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // VWAP Analysis
    if (method == "vwap") {
        AnalysisResultWidget *vwapWidget = getOrCreateAnalysisWidget("vwapWidget", "VWAP分析", "VWAP");

        vwapWidget->setTextContent("正在计算成交量加权平均价格...\n");
        analysisTabWidget->setCurrentWidget(vwapWidget);

        // Calculate indicators
        QVector<IndicatorResult> vwap = technicalIndicators_->calculateVWAP(klineData);

        // Convert to QPointF for chart display
        QVector<QPointF> vwapPoints;
        for (int i = 0; i < vwap.size(); ++i) vwapPoints.append(QPointF(i, vwap[i].value));

        // Display chart
        vwapWidget->getChartWidget()->displayVWAPChart(klineData, vwapPoints);

        // Generate text summary
        QString summary = generateIndicatorSummary("VWAP (成交量加权平均价格)", stockCode);

        if (!vwap.isEmpty()) {
            summary += "<h2>成交量加权平均价格</h2>";
            summary += "<table><tr><th>指标</th><th>数值</th><th>信号</th></tr>";
            summary += QString("<tr><td>VWAP</td><td><span class='highlight'>%1</span></td><td>%2</td></tr>")
                       .arg(vwap.last().value, 0, 'f', 2)
                       .arg(vwap.last().signal);
            summary += "</table>";
            summary += "<p class='info'>VWAP反映成交量加权的平均价格。价格高于VWAP：多头趋势 | 价格低于VWAP：空头趋势</p>";
        }

        vwapWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "vwap";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // Momentum Analysis
    if (method == "momentum_indicator") {
        AnalysisResultWidget *momentumWidget = getOrCreateAnalysisWidget("momentumIndicatorWidget", "动量指标分析", "动量指标");

        momentumWidget->setTextContent("正在计算动量指标...\n");
        analysisTabWidget->setCurrentWidget(momentumWidget);

        // Calculate indicators
        QVector<IndicatorResult> momentum = technicalIndicators_->calculateMomentum(klineData);

        // Convert to QPointF for chart display
        QVector<QPointF> momentumPoints;
        for (int i = 0; i < momentum.size(); ++i) momentumPoints.append(QPointF(i, momentum[i].value));

        // Display chart
        momentumWidget->getChartWidget()->displayMomentumChart(klineData, momentumPoints);

        // Generate text summary
        QString summary = generateIndicatorSummary("动量指标 (Momentum)", stockCode);

        if (!momentum.isEmpty()) {
            summary += "<h2>动量指标</h2>";
            summary += "<table><tr><th>指标</th><th>数值</th><th>信号</th></tr>";
            QString momentumClass = momentum.last().value > 0 ? "positive" : "negative";
            summary += QString("<tr><td>Momentum(10)</td><td><span class='%1'>%2</span></td><td>%3</td></tr>")
                       .arg(momentumClass)
                       .arg(momentum.last().value, 0, 'f', 2)
                       .arg(momentum.last().signal);
            summary += "</table>";
            summary += "<p class='info'>动量指标反映价格变化的速度和强度。正值表示上涨动量，负值表示下跌动量。</p>";
        }

        momentumWidget->setTextContent(summary);

        // Save to database
        AnalysisResult dbResult;
        dbResult.stockCode = stockCode;
        dbResult.analysisDate = QDateTime::currentDateTime().date();
        dbResult.analysisTime = QDateTime::currentDateTime();
        dbResult.algorithm = "momentum_indicator";
        dbResult.confidence = 0.8;
        dbResult.description = summary;
        dbManager_->saveAnalysisResult(dbResult);
    }

    // Trend Following Strategy
    if (method == "trend_following") {
        AnalysisResultWidget *trendFollowingWidget = getOrCreateAnalysisWidget("trendFollowingWidget", "趋势跟随策略", "趋势跟随");
        
        trendFollowingWidget->setTextContent("正在执行趋势跟随策略分析...\n");
        analysisTabWidget->setCurrentWidget(trendFollowingWidget);
        
        StrategyResult strategyResult = tradingStrategies_->trendFollowing(klineData, 50, 200);
        
        QString summary = "<html><head><style>"
                         "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }"
                         "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }"
                         "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }"
                         "table { border-collapse: collapse; width: 100%; margin: 8px 0; }"
                         "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }"
                         "td { padding: 5px; border: 1px solid #444; }"
                         "tr:nth-child(even) { background: #252525; }"
                         ".positive { color: #ff4444; font-weight: bold; }"
                         ".negative { color: #44ff44; font-weight: bold; }"
                         ".highlight { color: #4a9eff; font-weight: bold; }"
                         "</style></head><body>";
        
        summary += "<h1>趋势跟随策略</h1>";
        summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
                   .arg(stockCode)
                   .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
        
        summary += "<table><tr><th>指标</th><th>数值</th></tr>";
        QString returnClass = strategyResult.totalReturn > 0 ? "positive" : "negative";
        summary += QString("<tr><td>总收益率</td><td><span class='%1'>%2%%</span></td></tr>")
                   .arg(returnClass)
                   .arg(strategyResult.totalReturn, 0, 'f', 2);
        summary += QString("<tr><td>交易次数</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(strategyResult.totalTrades);
        summary += QString("<tr><td>胜率</td><td><span class='highlight'>%1%%</span></td></tr>")
                   .arg(strategyResult.winRate * 100.0, 0, 'f', 1);
        summary += QString("<tr><td>夏普比率</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(strategyResult.sharpeRatio, 0, 'f', 2);
        summary += "</table>";
        
        if (!strategyResult.summary.isEmpty()) {
            summary += QString("<p>%1</p>").arg(strategyResult.summary);
        }
        
        summary += "</body></html>";
        trendFollowingWidget->setTextContent(summary);
        
        // Draw strategy chart
        trendFollowingWidget->getChartWidget()->displayStrategyChart(strategyResult, klineData, "趋势跟随策略");
    }

    // Mean Reversion Strategy
    if (method == "mean_reversion") {
        AnalysisResultWidget *meanReversionWidget = getOrCreateAnalysisWidget("meanReversionWidget", "均值回归策略", "均值回归");
        
        meanReversionWidget->setTextContent("正在执行均值回归策略分析...\n");
        analysisTabWidget->setCurrentWidget(meanReversionWidget);
        
        StrategyResult strategyResult = tradingStrategies_->meanReversion(klineData);
        
        QString summary = "<html><head><style>"
                         "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }"
                         "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }"
                         "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }"
                         "table { border-collapse: collapse; width: 100%; margin: 8px 0; }"
                         "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }"
                         "td { padding: 5px; border: 1px solid #444; }"
                         "tr:nth-child(even) { background: #252525; }"
                         ".positive { color: #ff4444; font-weight: bold; }"
                         ".negative { color: #44ff44; font-weight: bold; }"
                         ".highlight { color: #4a9eff; font-weight: bold; }"
                         "</style></head><body>";
        
        summary += "<h1>均值回归策略</h1>";
        summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
                   .arg(stockCode)
                   .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
        
        summary += "<table><tr><th>指标</th><th>数值</th></tr>";
        QString returnClass = strategyResult.totalReturn > 0 ? "positive" : "negative";
        summary += QString("<tr><td>总收益率</td><td><span class='%1'>%2%%</span></td></tr>")
                   .arg(returnClass)
                   .arg(strategyResult.totalReturn, 0, 'f', 2);
        summary += QString("<tr><td>交易次数</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(strategyResult.totalTrades);
        summary += QString("<tr><td>胜率</td><td><span class='highlight'>%1%%</span></td></tr>")
                   .arg(strategyResult.winRate * 100.0, 0, 'f', 1);
        summary += QString("<tr><td>夏普比率</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(strategyResult.sharpeRatio, 0, 'f', 2);
        summary += "</table>";
        
        if (!strategyResult.summary.isEmpty()) {
            summary += QString("<p>%1</p>").arg(strategyResult.summary);
        }
        
        summary += "</body></html>";
        meanReversionWidget->setTextContent(summary);
        
        // Draw strategy chart
        meanReversionWidget->getChartWidget()->displayStrategyChart(strategyResult, klineData, "均值回归策略");
    }

    // Momentum Trading Strategy
    if (method == "momentum") {
        AnalysisResultWidget *momentumWidget = getOrCreateAnalysisWidget("momentumWidget", "动量交易策略", "动量交易");
        
        momentumWidget->setTextContent("正在执行动量交易策略分析...\n");
        analysisTabWidget->setCurrentWidget(momentumWidget);
        
        StrategyResult strategyResult = tradingStrategies_->momentumTrading(klineData);
        
        QString summary = "<html><head><style>"
                         "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }"
                         "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }"
                         "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }"
                         "table { border-collapse: collapse; width: 100%; margin: 8px 0; }"
                         "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }"
                         "td { padding: 5px; border: 1px solid #444; }"
                         "tr:nth-child(even) { background: #252525; }"
                         ".positive { color: #ff4444; font-weight: bold; }"
                         ".negative { color: #44ff44; font-weight: bold; }"
                         ".highlight { color: #4a9eff; font-weight: bold; }"
                         "</style></head><body>";
        
        summary += "<h1>动量交易策略</h1>";
        summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
                   .arg(stockCode)
                   .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
        
        summary += "<table><tr><th>指标</th><th>数值</th></tr>";
        QString returnClass = strategyResult.totalReturn > 0 ? "positive" : "negative";
        summary += QString("<tr><td>总收益率</td><td><span class='%1'>%2%%</span></td></tr>")
                   .arg(returnClass)
                   .arg(strategyResult.totalReturn, 0, 'f', 2);
        summary += QString("<tr><td>交易次数</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(strategyResult.totalTrades);
        summary += QString("<tr><td>胜率</td><td><span class='highlight'>%1%%</span></td></tr>")
                   .arg(strategyResult.winRate * 100.0, 0, 'f', 1);
        summary += QString("<tr><td>夏普比率</td><td><span class='highlight'>%1</span></td></tr>")
                   .arg(strategyResult.sharpeRatio, 0, 'f', 2);
        summary += "</table>";
        
        if (!strategyResult.summary.isEmpty()) {
            summary += QString("<p>%1</p>").arg(strategyResult.summary);
        }
        
        summary += "</body></html>";
        momentumWidget->setTextContent(summary);
        
        // Draw strategy chart
        momentumWidget->getChartWidget()->displayStrategyChart(strategyResult, klineData, "动量交易策略");
    }

    // Linear Regression Prediction
    if (method == "linear_regression") {
        AnalysisResultWidget *linearWidget = getOrCreateAnalysisWidget("linearRegressionWidget", "线性回归预测", "线性回归");
        
        linearWidget->setTextContent("正在执行线性回归预测...\n");
        analysisTabWidget->setCurrentWidget(linearWidget);
        
        QVector<MLPredictionResult> linearResults = mlPredictor_->linearRegression(klineData, 30);
        
        QString summary = "<html><head><style>"
                         "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }"
                         "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }"
                         "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }"
                         "table { border-collapse: collapse; width: 100%; margin: 8px 0; }"
                         "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }"
                         "td { padding: 5px; border: 1px solid #444; }"
                         "tr:nth-child(even) { background: #252525; }"
                         ".positive { color: #ff4444; font-weight: bold; }"
                         ".negative { color: #44ff44; font-weight: bold; }"
                         ".neutral { color: #ffaa44; font-weight: bold; }"
                         ".highlight { color: #4a9eff; font-weight: bold; }"
                         ".info { color: #aaa; font-size: 8pt; }"
                         "</style></head><body>";
        
        summary += "<h1>线性回归预测</h1>";
        summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
                   .arg(stockCode)
                   .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
        
        if (!linearResults.isEmpty()) {
            summary += "<table><tr><th>日期</th><th>预测价格</th><th>置信度</th></tr>";
            double currentPrice = klineData.last().close;
            for (int i = 0; i < qMin(15, linearResults.size()); ++i) {
                const MLPredictionResult& pred = linearResults[i];
                QString priceClass = pred.predictedPrice > currentPrice ? "positive" : "negative";
                summary += QString("<tr><td>%1</td><td><span class='%2'>%3</span></td><td>%4%%</td></tr>")
                           .arg(pred.predictionDate.toString("yyyy-MM-dd"))
                           .arg(priceClass)
                           .arg(pred.predictedPrice, 0, 'f', 2)
                           .arg(pred.confidence * 100.0, 0, 'f', 1);
            }
            summary += "</table>";
            if (!linearResults.isEmpty()) {
                summary += QString("<p class='info'>%1</p>").arg(linearResults.first().summary);
            }
        } else {
            summary += "<p class='info'>无法生成预测结果</p>";
        }
        
        summary += "</body></html>";
        linearWidget->setTextContent(summary);
        
        // Draw prediction chart
        linearWidget->getChartWidget()->displayMLPredictionChart(linearResults, klineData, "线性回归预测");
    }
    
    // Moving Average Prediction
    if (method == "moving_average") {
        AnalysisResultWidget *maWidget = getOrCreateAnalysisWidget("movingAverageWidget", "移动平均预测", "移动平均");
        
        maWidget->setTextContent("正在执行移动平均预测...\n");
        analysisTabWidget->setCurrentWidget(maWidget);
        
        QVector<MLPredictionResult> maResults = mlPredictor_->movingAveragePrediction(klineData, 30);
        
        QString summary = "<html><head><style>"
                         "body { font-family: 'Microsoft YaHei', Arial, sans-serif; font-size: 9pt; color: #e0e0e0; background: #1e1e1e; }"
                         "h1 { color: #4a9eff; font-size: 14pt; margin: 10px 0; }"
                         "h2 { color: #6ab7ff; font-size: 11pt; margin: 8px 0; border-bottom: 1px solid #444; padding-bottom: 3px; }"
                         "table { border-collapse: collapse; width: 100%; margin: 8px 0; }"
                         "th { background: #2a2a2a; color: #fff; padding: 6px; text-align: left; border: 1px solid #444; }"
                         "td { padding: 5px; border: 1px solid #444; }"
                         "tr:nth-child(even) { background: #252525; }"
                         ".positive { color: #ff4444; font-weight: bold; }"
                         ".negative { color: #44ff44; font-weight: bold; }"
                         ".neutral { color: #ffaa44; font-weight: bold; }"
                         ".highlight { color: #4a9eff; font-weight: bold; }"
                         ".info { color: #aaa; font-size: 8pt; }"
                         "</style></head><body>";
        
        summary += "<h1>移动平均预测</h1>";
        summary += QString("<p><strong>股票代码:</strong> <span class='highlight'>%1</span> | <strong>分析时间:</strong> %2</p>")
                   .arg(stockCode)
                   .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
        
        if (!maResults.isEmpty()) {
            summary += "<table><tr><th>日期</th><th>预测价格</th><th>置信度</th></tr>";
            double currentPrice = klineData.last().close;
            for (int i = 0; i < qMin(15, maResults.size()); ++i) {
                const MLPredictionResult& pred = maResults[i];
                QString priceClass = pred.predictedPrice > currentPrice ? "positive" : "negative";
                summary += QString("<tr><td>%1</td><td><span class='%2'>%3</span></td><td>%4%%</td></tr>")
                           .arg(pred.predictionDate.toString("yyyy-MM-dd"))
                           .arg(priceClass)
                           .arg(pred.predictedPrice, 0, 'f', 2)
                           .arg(pred.confidence * 100.0, 0, 'f', 1);
            }
            summary += "</table>";
            if (!maResults.isEmpty()) {
                summary += QString("<p class='info'>%1</p>").arg(maResults.first().summary);
            }
        } else {
            summary += "<p class='info'>无法生成预测结果</p>";
        }
        
        summary += "</body></html>";
        maWidget->setTextContent(summary);
        
        // Draw prediction chart
        maWidget->getChartWidget()->displayMLPredictionChart(maResults, klineData, "移动平均预测");
    }
}

void MainWindow::setKLineTypeForCurrentTab(KLineChartWidget::KLineType type) {
    int currentTabIndex = stockTabWidget->currentIndex();
    if (currentTabIndex < 0) return;
    
    QWidget *currentTab = stockTabWidget->widget(currentTabIndex);
    if (!currentTab) return;
    
    KLineChartWidget *klineWidget = currentTab->property("klineWidget").value<KLineChartWidget*>();
    if (klineWidget) {
        klineWidget->setKLineType(type);
    }
}

void MainWindow::loadStockList() {
    stockListWidget->clear();
    
    // 停止所有定时器
    for (QTimer *timer : stockUpdateTimers_.values()) {
        if (timer) {
            timer->stop();
            timer->deleteLater();
        }
    }
    stockUpdateTimers_.clear();

    if (!dbManager_) {
        qWarning() << "Database manager not initialized";
        return;
    }

    // Load from database - 列表中的股票就是数据库中的股票
    QVector<StockInfo> stocks = dbManager_->getAllStocks(false);
    qDebug() << "Loading" << stocks.size() << "stocks from database";
    
    for (const StockInfo& stock : stocks) {
        if (stock.code.isEmpty()) {
            continue;  // 跳过无效的股票代码
        }
        
        addStockToList(stock);
        
        // 所有列表中的股票都启用增量更新
        enableIncrementalDataUpdate(stock.code);
    }
    
    qDebug() << "Stock list loaded, total items:" << stockListWidget->count();
}

void MainWindow::addStockToList(const StockInfo& stock) {
    // 检查是否已存在
    for (int i = 0; i < stockListWidget->count(); ++i) {
        QListWidgetItem *item = stockListWidget->item(i);
        if (item->data(Qt::UserRole).toString() == stock.code) {
            // 已存在，更新widget（可能状态改变了）
            QString stockName = stock.name.isEmpty() ? stock.code : stock.name;
            QString displayText = QString("%1 - %2").arg(stock.code, stockName);
            createStockItemWidget(item, stock, displayText);
            return;
        }
    }

    // 处理股票名称为空的情况
    QString stockName = stock.name.isEmpty() ? stock.code : stock.name;
    QString displayText = QString("%1 - %2").arg(stock.code, stockName);
    QListWidgetItem *item = new QListWidgetItem();  // 不设置文本，避免重影
    item->setData(Qt::UserRole, stock.code);
    
    // 设置item大小以适应按钮
    item->setSizeHint(QSize(200, 30));
    
    stockListWidget->addItem(item);
    
    // 创建包含按钮的widget（widget中的label会显示文本）
    createStockItemWidget(item, stock, displayText);
}

void MainWindow::addStockToListOnly(const StockInfo& stock) {
    // 检查是否已存在于数据库
    bool inDatabase = false;
    if (dbManager_) {
        StockInfo existingStock = dbManager_->getStockByCode(stock.code);
        inDatabase = !existingStock.code.isEmpty();
    }
    
    // 如果已在数据库中，直接添加到列表（会显示减号按钮）
    if (inDatabase) {
        StockInfo stockToAdd = stock;
        if (dbManager_) {
            StockInfo dbStock = dbManager_->getStockByCode(stock.code);
            if (!dbStock.code.isEmpty()) {
                stockToAdd = dbStock;  // 使用数据库中的完整信息
            }
        }
        addStockToList(stockToAdd);
        enableIncrementalDataUpdate(stockToAdd.code);
    } else {
        // 不在数据库中，添加到列表（会显示加号按钮）
        addStockToList(stock);
    }
}

void MainWindow::createStockItemWidget(QListWidgetItem *item, const StockInfo& /*stock*/, const QString& displayText) {
    // Remove existing widget if any
    QWidget *existingWidget = stockListWidget->itemWidget(item);
    if (existingWidget) {
        stockListWidget->removeItemWidget(item);
        existingWidget->deleteLater();
    }
    
    QWidget *widget = new QWidget;
    QHBoxLayout *layout = new QHBoxLayout(widget);
    layout->setContentsMargins(5, 2, 5, 2);
    layout->setSpacing(5);
    
    QLabel *label = new QLabel(displayText);
    label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    layout->addWidget(label);
    
    QString stockCode = item->data(Qt::UserRole).toString();
    
    // 检查股票是否在数据库中
    bool inDatabase = false;
    if (dbManager_) {
        StockInfo dbStock = dbManager_->getStockByCode(stockCode);
        inDatabase = !dbStock.code.isEmpty();
    }
    
    if (inDatabase) {
        // 在数据库中，显示减号按钮（删除）
        QPushButton *removeButton = new QPushButton("-");
        removeButton->setFixedSize(25, 25);
        removeButton->setToolTip("删除股票及其所有相关数据");
        layout->addWidget(removeButton);
        
        connect(removeButton, &QPushButton::clicked, this, [this, stockCode, item]() {
            // Confirm deletion
            QMessageBox::StandardButton reply = QMessageBox::question(
                this, "确认删除", 
                QString("确定要删除股票 %1 及其所有相关数据（K线数据、分析结果等）吗？").arg(stockCode),
                QMessageBox::Yes | QMessageBox::No);
            
            if (reply == QMessageBox::Yes) {
                if (dbManager_) {
                    DatabaseResult result = dbManager_->removeStock(stockCode);
                    if (result.success) {
                        qDebug() << "Stock deleted successfully:" << stockCode;
                        
                        // 清空数据表格
                        stockDataTable->clearContents();
                        stockDataTable->setRowCount(0);
                        
                        // 清空K线图（如果当前选中的是这个股票）
                        if (currentStockCode_ == stockCode) {
                            // 清空当前Tab的K线图
                            int currentTabIndex = stockTabWidget->currentIndex();
                            if (currentTabIndex >= 0) {
                                QWidget *currentTab = stockTabWidget->widget(currentTabIndex);
                                if (currentTab) {
                                    KLineChartWidget *klineWidget = currentTab->property("klineWidget").value<KLineChartWidget*>();
                                    if (klineWidget) {
                                        klineWidget->clearData();
                                    }
                                }
                            }
                            currentStockCode_.clear();
                            currentStockData_ = StockData();
                        }
                        
                        // Remove from list
                        int row = stockListWidget->row(item);
                        if (row >= 0) {
                            QListWidgetItem *removedItem = stockListWidget->takeItem(row);
                            delete removedItem;
                        }
                        
                        // Stop incremental update timer
                        disableIncrementalDataUpdate(stockCode);
                        
                        // Close tab if exists
                        for (int i = stockTabWidget->count() - 1; i >= 0; --i) {
                            QWidget *tab = stockTabWidget->widget(i);
                            if (tab && tab->property("stockCode").toString() == stockCode) {
                                stockTabWidget->removeTab(i);
                                delete tab;
                            }
                        }
                        
                        // 如果删除了当前选中的股票，禁用按钮
                        if (currentStockCode_ == stockCode || currentStockCode_.isEmpty()) {
                            // Refresh and analyze buttons are now in Tab toolbars
                        }
                    } else {
                        qWarning() << "Failed to delete stock:" << result.errorMessage;
                        QMessageBox::warning(this, "删除失败", 
                                           QString("删除股票失败: %1").arg(result.errorMessage));
                    }
                }
            }
        });
    } else {
        // 不在数据库中，显示加号按钮（添加到数据库）
        QPushButton *addButton = new QPushButton("+");
        addButton->setFixedSize(25, 25);
        addButton->setToolTip("保存到数据库");
        layout->addWidget(addButton);
        
        connect(addButton, &QPushButton::clicked, this, [this, stockCode, item, displayText]() {
            qDebug() << "Add button clicked for stock:" << stockCode;
            // 添加到数据库
            if (dbManager_) {
                StockInfo stockToAdd = dbManager_->getStockByCode(stockCode);
                if (stockToAdd.code.isEmpty()) {
                    // 如果不在数据库中，构造股票信息
                    stockToAdd.code = stockCode;
                    // 从displayText中提取名称（格式：代码 - 名称）
                    QStringList parts = displayText.split(" - ");
                    if (parts.size() >= 2) {
                        stockToAdd.name = parts[1].trimmed();
                    } else {
                        stockToAdd.name = stockCode;  // 使用代码作为默认名称
                    }
                    if (stockToAdd.market.isEmpty()) {
                        // Detect market based on stock code
                        QString normalizedCode = normalizeStockCode(stockCode);
                        if (normalizedCode.length() == 5 && normalizedCode.startsWith("0")) {
                            // Hong Kong stock (5-digit code starting with 0)
                            stockToAdd.market = "HK";
                        } else if (normalizedCode.startsWith("6") || normalizedCode.startsWith("688")) {
                            stockToAdd.market = "SH";
                        } else {
                            stockToAdd.market = "SZ";
                        }
                    }
                    if (stockToAdd.type.isEmpty()) {
                        stockToAdd.type = "stock";
                    }
                    
                    qDebug() << "Adding stock to database:" << stockToAdd.code << stockToAdd.name;
                    DatabaseResult result = dbManager_->addStock(stockToAdd);
                    if (!result.success) {
                        qWarning() << "Failed to add stock:" << result.errorMessage;
                        QMessageBox::warning(this, "错误", QString("添加股票失败: %1").arg(result.errorMessage));
                        return;
                    }
                    qDebug() << "Stock added successfully";
                }
                
                // 从数据库重新获取并更新widget（显示减号按钮）
                StockInfo updatedStock = dbManager_->getStockByCode(stockCode);
                if (!updatedStock.code.isEmpty()) {
                    qDebug() << "Updating widget for stock:" << updatedStock.code << updatedStock.name;
                    QString stockName = updatedStock.name.isEmpty() ? updatedStock.code : updatedStock.name;
                    QString newDisplayText = QString("%1 - %2").arg(updatedStock.code, stockName);
                    createStockItemWidget(item, updatedStock, newDisplayText);
                    enableIncrementalDataUpdate(updatedStock.code);
                } else {
                    qWarning() << "Failed to retrieve stock from database after adding";
                }
            }
        });
    }
    
    stockListWidget->setItemWidget(item, widget);
}

void MainWindow::addStockToDatabaseAndList(const StockInfo& stock) {
    // 检查是否已存在于数据库
    StockInfo existingStock;
    if (dbManager_) {
        existingStock = dbManager_->getStockByCode(stock.code);
    }

    if (existingStock.code.isEmpty()) {
        // 添加到数据库
        StockInfo stockToAdd = stock;
        if (stockToAdd.market.isEmpty()) {
            // 自动判断市场
            QString normalizedCode = normalizeStockCode(stockToAdd.code);
            if (normalizedCode.length() == 5 && normalizedCode.startsWith("0")) {
                // Hong Kong stock (5-digit code starting with 0)
                stockToAdd.market = "HK";
            } else if (normalizedCode.startsWith("6") || normalizedCode.startsWith("688")) {
                stockToAdd.market = "SH";
            } else {
                stockToAdd.market = "SZ";
            }
        }
        if (stockToAdd.type.isEmpty()) {
            stockToAdd.type = "stock";
        }

        if (dbManager_) {
            DatabaseResult result = dbManager_->addStock(stockToAdd);
            if (result.success) {
                qDebug() << "Stock added to database:" << stockToAdd.code << stockToAdd.name;
                // 从数据库重新获取
                existingStock = dbManager_->getStockByCode(stockToAdd.code);
                // 启用增量更新
                enableIncrementalDataUpdate(existingStock.code);
            } else {
                qWarning() << "Failed to add stock to database:" << result.errorMessage;
                return;  // 添加失败，不添加到列表
            }
        }
    } else {
        // 股票已存在，启用增量更新
        enableIncrementalDataUpdate(existingStock.code);
    }

    // 添加到列表
    if (!existingStock.code.isEmpty()) {
        addStockToList(existingStock);
    }
}

void MainWindow::addSelectedStocksToList(const QVector<StockInfo>& stocks) {
    if (stocks.isEmpty()) {
        return;
    }

    int addedCount = 0;
    for (const StockInfo& stock : stocks) {
        addStockToListOnly(stock);
        addedCount++;
    }

    // 清空选择状态
    QVector<StockInfo> currentStocks;
    for (int i = 0; i < searchModel->rowCount(); ++i) {
        currentStocks.append(searchModel->getStockAt(i));
    }
    searchModel->setStocks(currentStocks);

    QMessageBox::information(this, "完成", QString("成功添加 %1 只股票到列表").arg(addedCount));
    searchLineEdit->clear();
}

void MainWindow::updateStockDataDisplay(const QString &stockCode) {
    if (!dbManager_) {
        return;
    }

    // Load from database - 使用0表示无限制，获取所有数据
    QVector<StockKLine> klineData = dbManager_->getKLineData(stockCode, QDateTime(), QDateTime(), 0);
    displayKLineData(klineData);
}

void MainWindow::displayKLineData(const QVector<StockKLine>& klineData) {
    qDebug() << "displayKLineData called with" << klineData.size() << "records";
    // Note: Table sorting does not affect K-line chart
    // K-line chart uses its own data copy and always displays in time order
    stockDataTable->clearContents();
    stockDataTable->setRowCount(0);

    if (klineData.isEmpty()) {
        qDebug() << "displayKLineData: klineData is empty, returning";
        return;
    }

    // 显示最近的数据（倒序）
    for (int i = klineData.size() - 1; i >= 0; --i) {
        const StockKLine& kline = klineData[i];
        int row = stockDataTable->rowCount();
        stockDataTable->insertRow(row);

        // 根据涨跌情况设置颜色
        QColor textColor;
        if (i == klineData.size() - 1) {
            // 第一行（最新数据），与前一天比较
            if (klineData.size() > 1) {
                const StockKLine& prevKline = klineData[klineData.size() - 2];
                if (kline.close > prevKline.close) {
                    textColor = QColor(255, 0, 0);  // 红色 - 涨
                } else if (kline.close < prevKline.close) {
                    textColor = QColor(0, 128, 0);  // 绿色 - 跌
                } else {
                    textColor = QColor(128, 128, 128);  // 灰色 - 横盘
                }
            } else {
                textColor = QColor(128, 128, 128);  // 灰色 - 只有一条数据
            }
        } else {
            // 其他行，与下一行（时间上更近的数据）比较
            const StockKLine& nextKline = klineData[i + 1];
            if (kline.close > nextKline.close) {
                textColor = QColor(255, 0, 0);  // 红色 - 涨
            } else if (kline.close < nextKline.close) {
                textColor = QColor(0, 128, 0);  // 绿色 - 跌
            } else {
                textColor = QColor(128, 128, 128);  // 灰色 - 横盘
            }
        }

        // 创建表格项并设置颜色
        // 使用自定义排序项类确保正确排序
        
        // 日期列：使用QDateTime作为排序数据
        SortableTableWidgetItem* dateItem = new SortableTableWidgetItem(kline.dateTime.toString("yyyy-MM-dd"));
        dateItem->setData(Qt::UserRole, kline.dateTime);  // Store QDateTime for sorting
        
        // 价格列：使用数字类型进行排序
        SortableTableWidgetItem* openItem = new SortableTableWidgetItem(QString::number(kline.open, 'f', 2));
        openItem->setData(Qt::UserRole, kline.open);
        
        SortableTableWidgetItem* highItem = new SortableTableWidgetItem(QString::number(kline.high, 'f', 2));
        highItem->setData(Qt::UserRole, kline.high);
        
        SortableTableWidgetItem* lowItem = new SortableTableWidgetItem(QString::number(kline.low, 'f', 2));
        lowItem->setData(Qt::UserRole, kline.low);
        
        SortableTableWidgetItem* closeItem = new SortableTableWidgetItem(QString::number(kline.close, 'f', 2));
        closeItem->setData(Qt::UserRole, kline.close);
        
        // 成交量列：使用数字类型进行排序
        SortableTableWidgetItem* volumeItem = new SortableTableWidgetItem(QString::number(kline.volume, 'f', 0));
        volumeItem->setData(Qt::UserRole, kline.volume);

        // 设置颜色到价格相关的列
        openItem->setForeground(textColor);
        highItem->setForeground(textColor);
        lowItem->setForeground(textColor);
        closeItem->setForeground(textColor);
        volumeItem->setForeground(textColor);

        // 设置表格项
        stockDataTable->setItem(row, 0, dateItem);
        stockDataTable->setItem(row, 1, openItem);
        stockDataTable->setItem(row, 2, highItem);
        stockDataTable->setItem(row, 3, lowItem);
        stockDataTable->setItem(row, 4, closeItem);
        stockDataTable->setItem(row, 5, volumeItem);
    }

    stockDataTable->resizeColumnsToContents();
    qDebug() << "displayKLineData: Added" << stockDataTable->rowCount() << "rows to table";
}

// 规范化股票代码，提取纯数字部分
QString MainWindow::normalizeStockCode(const QString& code) const {
    QString normalized = code;
    // 如果以"sh"或"sz"开头，去掉前缀
    if (normalized.startsWith("sh") || normalized.startsWith("sz")) {
        normalized = normalized.mid(2);
    }
    return normalized;
}

void MainWindow::enableIncrementalDataUpdate(const QString& stockCode) {
    // 创建或获取该股票的定时器
    if (!stockUpdateTimers_.contains(stockCode)) {
        QTimer *timer = new QTimer(this);
        timer->setInterval(60000);  // 60秒刷新一次
        connect(timer, &QTimer::timeout, this, [this, stockCode]() {
            if (dataFetcher_) {
                qDebug() << "Incremental update for persistent stock:" << stockCode;
                dataFetcher_->fetchStockData(stockCode, FetchStrategy::APIOnly);
            }
        });
        stockUpdateTimers_[stockCode] = timer;
    }
    
    // 启动定时器
    stockUpdateTimers_[stockCode]->start();
    qDebug() << "Enabled incremental data update for:" << stockCode;
}

void MainWindow::disableIncrementalDataUpdate(const QString& stockCode) {
    if (stockUpdateTimers_.contains(stockCode)) {
        stockUpdateTimers_[stockCode]->stop();
        qDebug() << "Disabled incremental data update for:" << stockCode;
    }
}

void MainWindow::onStockDataReady(const QString& stockCode, const StockData& data) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    QString normalizedCurrent = normalizeStockCode(currentStockCode_);

    qDebug() << "onStockDataReady called for stock:" << stockCode << "(" << normalizedReceived << ") current:" << currentStockCode_ << "(" << normalizedCurrent << ")";

    // 查找对应的Tab并更新
    bool tabFound = false;
    for (int i = 0; i < stockTabWidget->count(); ++i) {
        QWidget *tab = stockTabWidget->widget(i);
        if (tab) {
            QString tabStockCode = tab->property("stockCode").toString();
            QString normalizedTab = normalizeStockCode(tabStockCode);

            if (normalizedReceived == normalizedTab) {
                // 找到对应的Tab，更新其中的组件
                tabFound = true;
                currentStockData_ = data;

                QVector<StockKLine> klineData = data.getKLineData();
                qDebug() << "Received" << klineData.size() << "K-line records for" << stockCode;

                // 更新K线图
                KLineChartWidget *klineWidget = tab->property("klineWidget").value<KLineChartWidget*>();
                if (klineWidget) {
                    qDebug() << "Updating K-line chart for tab:" << i;
                    klineWidget->setKLineData(klineData);
                }

                // 更新数据表格（只有当前选中的股票才更新左侧表格）
                if (normalizedReceived == normalizedCurrent) {
                    qDebug() << "Updating data table for current stock:" << stockCode;
                    displayKLineData(klineData);
                } else {
                    qDebug() << "Not updating data table - stock mismatch. Received:" << normalizedReceived << "Current:" << normalizedCurrent;
                }
                break;
            }
        }
    }
    
    // 如果没有找到对应的Tab，但当前选中的股票代码匹配，也更新数据表格
    // 这可以处理未保存到数据库的股票（没有Tab但数据已获取）
    if (!tabFound && normalizedReceived == normalizedCurrent) {
        qDebug() << "Tab not found but stock matches current, updating data table for:" << stockCode;
        currentStockData_ = data;
        QVector<StockKLine> klineData = data.getKLineData();
        displayKLineData(klineData);
    }
}

void MainWindow::onKLineDataReady(const QString& stockCode, const QVector<StockKLine>& klineData) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    QString normalizedCurrent = normalizeStockCode(currentStockCode_);

    if (normalizedReceived == normalizedCurrent) {
        displayKLineData(klineData);
    }
}

void MainWindow::onMinuteDataReady(const QString& stockCode, const QVector<StockKLine>& minuteData) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    
    // 查找对应的Tab并更新K线图
    for (int i = 0; i < stockTabWidget->count(); ++i) {
        QWidget *tab = stockTabWidget->widget(i);
        if (!tab) continue;
        
        QString tabStockCode = tab->property("stockCode").toString();
        if (normalizeStockCode(tabStockCode) == normalizedReceived) {
            KLineChartWidget *klineWidget = tab->property("klineWidget").value<KLineChartWidget*>();
            if (klineWidget) {
                // 设置分时数据并切换到分时图
                klineWidget->setKLineData(minuteData);
                klineWidget->setKLineType(KLineChartWidget::Minute);
                
                // 更新K线类型选择器
                QComboBox *klineTypeCombo = tab->property("klineTypeCombo").value<QComboBox*>();
                if (klineTypeCombo) {
                    klineTypeCombo->setCurrentIndex(0);  // 设置为分时
                }
                
                qDebug() << "Updated minute data for tab:" << stockCode << "with" << minuteData.size() << "records";
            }
            break;
        }
    }
}

void MainWindow::onDataUpdated(const QString& stockCode) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    QString normalizedCurrent = normalizeStockCode(currentStockCode_);

    if (normalizedReceived == normalizedCurrent) {
        updateStockDataDisplay(stockCode);
    }
    
    // Re-enable refresh button in the Tab toolbar
    for (int i = 0; i < stockTabWidget->count(); ++i) {
        QWidget *tab = stockTabWidget->widget(i);
        if (tab) {
            QString tabStockCode = tab->property("stockCode").toString();
            if (normalizeStockCode(tabStockCode) == normalizedReceived) {
                QPushButton *refreshBtn = tab->property("refreshButton").value<QPushButton*>();
                if (refreshBtn) {
                    refreshBtn->setEnabled(true);
                    refreshBtn->setText("刷新数据");
                }
                break;
            }
        }
    }
}

void MainWindow::onFetchError(const QString& errorMessage) {
    QMessageBox::warning(this, "数据获取错误", errorMessage);

    // Re-enable refresh button in all Tab toolbars
    for (int i = 0; i < stockTabWidget->count(); ++i) {
        QWidget *tab = stockTabWidget->widget(i);
        if (tab) {
            QPushButton *refreshBtn = tab->property("refreshButton").value<QPushButton*>();
            if (refreshBtn) {
                refreshBtn->setEnabled(true);
                refreshBtn->setText("刷新数据");
            }
        }
    }
}

void MainWindow::onTabCloseRequested(int index) {
    if (index == 0) {
        // 第一个Tab是web页面，不允许关闭
        QMessageBox::information(this, "提示", "默认的股市资讯页面无法关闭");
        return;
    }

    // 关闭Tab
    QWidget *tabContent = stockTabWidget->widget(index);
    stockTabWidget->removeTab(index);
    delete tabContent;
}

void MainWindow::onCurrentTabChanged(int index) {
    if (index >= 0) {
        // 更新当前选中的股票代码
        QWidget *currentTab = stockTabWidget->widget(index);
        if (currentTab) {
            // 从Tab的属性中获取股票代码
            QString stockCode = currentTab->property("stockCode").toString();
            if (!stockCode.isEmpty()) {
                currentStockCode_ = stockCode;
            }
        }
    }
}

void MainWindow::createWebTab() {
    QWidget *webTab = new QWidget;
    QVBoxLayout *webLayout = new QVBoxLayout(webTab);

#ifdef QT_WEBENGINE_AVAILABLE
    // 使用QWebEngineView显示网页（如果WebEngine可用）
    QWebEngineView *webView = new QWebEngineView;
    webView->setUrl(QUrl("https://www.eastmoney.com/"));
    webLayout->addWidget(webView);
#else
    // 使用QTextBrowser显示股市资讯（WebEngine不可用时的替代方案）
    QTextBrowser *infoBrowser = new QTextBrowser;
    infoBrowser->setOpenExternalLinks(true);
    infoBrowser->setHtml(getMarketInfoHtml());
    webLayout->addWidget(infoBrowser);

    // 添加刷新按钮
    QPushButton *refreshInfoButton = new QPushButton("刷新资讯");
    connect(refreshInfoButton, &QPushButton::clicked, [infoBrowser, this]() {
        infoBrowser->setHtml(getMarketInfoHtml());
    });
    webLayout->addWidget(refreshInfoButton);
#endif

    // 设置Tab属性
    webTab->setProperty("isWebTab", true);

    // 添加到TabWidget（设为不可关闭）
    int tabIndex = stockTabWidget->addTab(webTab, "股市资讯");
    stockTabWidget->tabBar()->setTabButton(tabIndex, QTabBar::RightSide, nullptr); // 移除关闭按钮
}

QString MainWindow::getMarketInfoHtml() {
    return QString(R"(
        <!DOCTYPE html>
        <html>
        <head>
            <meta charset="utf-8">
            <style>
                body { font-family: Arial, sans-serif; margin: 20px; }
                h2 { color: #333; border-bottom: 2px solid #007acc; padding-bottom: 10px; }
                .market-links { margin: 20px 0; }
                .link-group { margin: 15px 0; }
                .link-group h3 { color: #555; margin-bottom: 10px; }
                a { color: #007acc; text-decoration: none; margin: 0 15px 5px 0; display: inline-block; }
                a:hover { text-decoration: underline; }
                .note { color: #666; font-style: italic; margin-top: 20px; padding: 10px; background: #f0f0f0; border-radius: 5px; }
            </style>
        </head>
        <body>
            <h2>股市资讯中心</h2>

            <div class="market-links">
                <div class="link-group">
                    <h3>主要财经网站</h3>
                    <a href="https://finance.sina.com.cn/" target="_blank">新浪财经</a>
                    <a href="https://www.eastmoney.com/" target="_blank">东方财富</a>
                    <a href="https://finance.qq.com/" target="_blank">腾讯财经</a>
                    <a href="https://www.163.com/money/" target="_blank">网易财经</a>
                    <a href="https://finance.ifeng.com/" target="_blank">凤凰财经</a>
                </div>

                <div class="link-group">
                    <h3>数据查询平台</h3>
                    <a href="https://data.eastmoney.com/" target="_blank">东方财富数据</a>
                    <a href="https://www.jqka.com/" target="_blank">聚宽量化</a>
                    <a href="https://tushare.pro/" target="_blank">Tushare</a>
                    <a href="https://akshare.xyz/" target="_blank">AKShare</a>
                </div>

                <div class="link-group">
                    <h3>指数查询</h3>
                    <a href="https://finance.sina.com.cn/realstock/company/sh000001/nc.shtml" target="_blank">上证指数</a>
                    <a href="https://finance.sina.com.cn/realstock/company/sz399001/nc.shtml" target="_blank">深证成指</a>
                    <a href="https://finance.sina.com.cn/realstock/company/sz399006/nc.shtml" target="_blank">创业板指</a>
                    <a href="https://finance.sina.com.cn/realstock/company/sh000300/nc.shtml" target="_blank">沪深300</a>
                </div>

                <div class="link-group">
                    <h3>行业资讯</h3>
                    <a href="https://finance.sina.com.cn/stock/" target="_blank">股票频道</a>
                    <a href="https://finance.sina.com.cn/fund/" target="_blank">基金频道</a>
                    <a href="https://finance.sina.com.cn/bond/" target="_blank">债券频道</a>
                    <a href="https://finance.sina.com.cn/forex/" target="_blank">外汇频道</a>
                </div>
            </div>

            <div class="note">
                <strong>提示：</strong>点击上方链接可在浏览器中打开相应网站查看实时股市资讯。
                如需在应用内直接浏览网页，请安装Qt WebEngine组件。
            </div>
        </body>
        </html>
    )");
}


void MainWindow::createStockTab(const QString& stockCode, const QString& stockName) {
    // 创建Tab内容widget
    QWidget *tabContent = new QWidget;
    tabContent->setProperty("stockCode", stockCode);

    QVBoxLayout *tabLayout = new QVBoxLayout(tabContent);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->setSpacing(0);

    // 创建Tab工具栏 - 只包含K线类型按钮
    QToolBar *tabToolBar = new QToolBar;
    tabToolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    tabToolBar->setMovable(false);
    
    // K线类型按钮组
    QLabel *klineTypeLabel = new QLabel("K线:");
    klineTypeLabel->setFont(QFont("Microsoft YaHei", 9));
    tabToolBar->addWidget(klineTypeLabel);
    
    QPushButton *minuteBtn = new QPushButton("分时");
    QPushButton *dailyBtn = new QPushButton("日K");
    QPushButton *fiveDayBtn = new QPushButton("5日K");
    QPushButton *yearlyBtn = new QPushButton("年K");
    
    QFont klineBtnFont("Microsoft YaHei", 9);
    minuteBtn->setFont(klineBtnFont);
    dailyBtn->setFont(klineBtnFont);
    fiveDayBtn->setFont(klineBtnFont);
    yearlyBtn->setFont(klineBtnFont);
    
    minuteBtn->setMaximumHeight(24);
    dailyBtn->setMaximumHeight(24);
    fiveDayBtn->setMaximumHeight(24);
    yearlyBtn->setMaximumHeight(24);
    
    // Set default button (日K) as checked
    dailyBtn->setCheckable(true);
    dailyBtn->setChecked(true);
    minuteBtn->setCheckable(true);
    fiveDayBtn->setCheckable(true);
    yearlyBtn->setCheckable(true);
    
    // Connect K-line type buttons
    connect(minuteBtn, &QPushButton::clicked, this, [this, stockCode, minuteBtn, dailyBtn, fiveDayBtn, yearlyBtn]() {
        minuteBtn->setChecked(true);
        dailyBtn->setChecked(false);
        fiveDayBtn->setChecked(false);
        yearlyBtn->setChecked(false);
        setKLineTypeForCurrentTab(KLineChartWidget::Minute);
    });
    
    connect(dailyBtn, &QPushButton::clicked, this, [this, stockCode, minuteBtn, dailyBtn, fiveDayBtn, yearlyBtn]() {
        minuteBtn->setChecked(false);
        dailyBtn->setChecked(true);
        fiveDayBtn->setChecked(false);
        yearlyBtn->setChecked(false);
        setKLineTypeForCurrentTab(KLineChartWidget::Daily);
    });
    
    connect(fiveDayBtn, &QPushButton::clicked, this, [this, stockCode, minuteBtn, dailyBtn, fiveDayBtn, yearlyBtn]() {
        minuteBtn->setChecked(false);
        dailyBtn->setChecked(false);
        fiveDayBtn->setChecked(true);
        yearlyBtn->setChecked(false);
        setKLineTypeForCurrentTab(KLineChartWidget::FiveDay);
    });
    
    connect(yearlyBtn, &QPushButton::clicked, this, [this, stockCode, minuteBtn, dailyBtn, fiveDayBtn, yearlyBtn]() {
        minuteBtn->setChecked(false);
        dailyBtn->setChecked(false);
        fiveDayBtn->setChecked(false);
        yearlyBtn->setChecked(true);
        setKLineTypeForCurrentTab(KLineChartWidget::Yearly);
    });
    
    tabToolBar->addWidget(minuteBtn);
    tabToolBar->addWidget(dailyBtn);
    tabToolBar->addWidget(fiveDayBtn);
    tabToolBar->addWidget(yearlyBtn);
    
    // 存储K线类型按钮到Tab中
    tabContent->setProperty("minuteBtn", QVariant::fromValue(minuteBtn));
    tabContent->setProperty("dailyBtn", QVariant::fromValue(dailyBtn));
    tabContent->setProperty("fiveDayBtn", QVariant::fromValue(fiveDayBtn));
    tabContent->setProperty("yearlyBtn", QVariant::fromValue(yearlyBtn));
    
    tabLayout->addWidget(tabToolBar);

    // 创建分栏布局
    QSplitter *tabSplitter = new QSplitter(Qt::Vertical);
    tabSplitter->setChildrenCollapsible(false);

    // K线图区域 - 移除GroupBox，直接使用widget，更紧凑
    KLineChartWidget *klineWidget = new KLineChartWidget;
    klineWidget->setMinimumHeight(350);  // 稍微降低最小高度
    connect(klineWidget, &KLineChartWidget::klineHovered,
            this, [this](const StockKLine& kline, const QPointF& price) {
                // 可以在这里显示详细信息
                Q_UNUSED(kline)
                Q_UNUSED(price)
            });

    // 存储K线组件到Tab中（通过动态属性）
    tabContent->setProperty("klineWidget", QVariant::fromValue(klineWidget));

    tabSplitter->addWidget(klineWidget);

    // 分析结果区域 - 按需创建Tab，只有选择分析方法时才创建对应的Tab
    QTabWidget *analysisTabWidget = new QTabWidget;
    analysisTabWidget->setTabsClosable(false);
    analysisTabWidget->setTabPosition(QTabWidget::South);  // Tab在底部
    analysisTabWidget->setDocumentMode(true);  // 更紧凑的Tab样式
    
    // 存储分析Tab组件到Tab中（不预先创建任何分析结果widget）
    tabContent->setProperty("analysisTabWidget", QVariant::fromValue(analysisTabWidget));

    tabSplitter->addWidget(analysisTabWidget);

    tabSplitter->setStretchFactor(0, 7);  // Chart area (70%)
    tabSplitter->setStretchFactor(1, 3);  // Analysis area (30%)
    tabSplitter->setHandleWidth(2);  // 更细的分隔条

    tabLayout->addWidget(tabSplitter);

    // 添加Tab
    QString tabTitle = QString("%1-%2").arg(stockCode, stockName);
    int tabIndex = stockTabWidget->addTab(tabContent, tabTitle);
    stockTabWidget->setCurrentIndex(tabIndex);

    currentStockCode_ = stockCode;
}

void MainWindow::setupStatusBar() {
    statusBar = new QStatusBar(this);
    setStatusBar(statusBar);
    
    // 市场信息显示
    statusMarketInfo = new QLabel("市场指数: 加载中...");
    statusMarketInfo->setFont(QFont("Microsoft YaHei", 9));
    statusBar->addPermanentWidget(statusMarketInfo);
    
    // 默认状态信息
    statusBar->showMessage("就绪", 2000);
    
    // TODO: 可以在这里添加定时更新市场指数的功能
}
