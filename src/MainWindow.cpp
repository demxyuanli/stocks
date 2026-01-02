#include "MainWindow.h"
#include <QApplication>
#include <QScreen>
#include <QMessageBox>
#include <QCompleter>
#include <QStringListModel>
#include "SquareRootAnalysis.h"

MainWindow::MainWindow(QWidget *parent) 
    : QMainWindow(parent)
    , apiClient_(nullptr)
    , dataFetcher_(nullptr)
    , dbManager_(nullptr)
    , currentStockCode_("")
{
    setWindowTitle("中国股票分析");
    setMinimumSize(1200, 800);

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
    
    // Initialize analysis engine
    analysisEngine_ = new SquareRootAnalysis(this);
    connect(analysisEngine_, &SquareRootAnalysis::analysisCompleted,
            this, [this](const SquareRootAnalysisResult& result) {
                // Display analysis results
                analysisTextEdit->setPlainText(result.summary);
                
                // Save to database
                if (dbManager_) {
                    AnalysisResult dbResult;
                    dbResult.stockCode = result.stockCode;
                    dbResult.analysisDate = result.analysisTime.date();
                    dbResult.analysisTime = result.analysisTime;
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
            dataFetcher_->searchStock(text);
        }
    });
}

void MainWindow::setupUI() {
    centralWidget = new QWidget;
    setCentralWidget(centralWidget);

    mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(5, 5, 5, 5);
    mainLayout->setSpacing(5);

    setupToolbar();

    // Main splitter for left/right panels
    mainSplitter = new QSplitter(Qt::Horizontal);
    mainSplitter->setChildrenCollapsible(false);

    setupLeftPanel();
    setupRightPanel();

    mainSplitter->setStretchFactor(0, 3);  // Left panel: 30%
    mainSplitter->setStretchFactor(1, 7);  // Right panel: 70%

    mainLayout->addWidget(mainSplitter);
}

void MainWindow::setupToolbar() {
    toolbar = addToolBar("主工具栏");
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->setMovable(false);

    // Search components - 使用QLineEdit配合QCompleter以获得更好的控制
    searchLineEdit = new QLineEdit;
    searchLineEdit->setMinimumWidth(300);
    searchLineEdit->setPlaceholderText("输入股票代码或名称...");

    // 创建自动完成器
    searchCompleter = new QCompleter(this);
    searchCompleter->setCaseSensitivity(Qt::CaseInsensitive);
    searchCompleter->setCompletionMode(QCompleter::PopupCompletion);
    searchLineEdit->setCompleter(searchCompleter);

    searchButton = new QPushButton("查询");
    searchButton->setMinimumWidth(80);
    connect(searchButton, &QPushButton::clicked, this, &MainWindow::onSearchButtonClicked);
    connect(searchLineEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    connect(searchCompleter, QOverload<const QString &>::of(&QCompleter::activated),
            this, &MainWindow::onSearchItemSelected);

    toolbar->addWidget(new QLabel("股票搜索: "));
    toolbar->addWidget(searchLineEdit);
    toolbar->addWidget(searchButton);
    toolbar->addSeparator();

    // Action buttons
    refreshButton = new QPushButton("刷新数据");
    analyzeButton = new QPushButton("分析数据");

    connect(refreshButton, &QPushButton::clicked, this, &MainWindow::onRefreshDataClicked);
    connect(analyzeButton, &QPushButton::clicked, this, &MainWindow::onAnalyzeDataClicked);

    toolbar->addWidget(refreshButton);
    toolbar->addWidget(analyzeButton);

    // Initially disable action buttons
    refreshButton->setEnabled(false);
    analyzeButton->setEnabled(false);
}

void MainWindow::setupLeftPanel() {
    leftPanel = new QWidget;
    leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(5, 5, 5, 5);

    // Left panel splitter
    leftSplitter = new QSplitter(Qt::Vertical);
    leftSplitter->setChildrenCollapsible(false);

    // Stock list group
    stockListGroup = new QGroupBox("股票列表");
    QVBoxLayout *listLayout = new QVBoxLayout(stockListGroup);

    stockListWidget = new QListWidget;
    stockListWidget->setMaximumHeight(300);
    connect(stockListWidget, &QListWidget::itemClicked, this, &MainWindow::onStockSelected);

    listLayout->addWidget(stockListWidget);
    leftSplitter->addWidget(stockListGroup);

    // Stock data group
    stockDataGroup = new QGroupBox("股票数据");
    QVBoxLayout *dataLayout = new QVBoxLayout(stockDataGroup);

    stockDataTable = new QTableWidget;
    stockDataTable->setColumnCount(6);
    stockDataTable->setHorizontalHeaderLabels({"日期", "开盘", "最高", "最低", "收盘", "成交量"});
    stockDataTable->horizontalHeader()->setStretchLastSection(true);
    stockDataTable->setAlternatingRowColors(true);
    stockDataTable->setSelectionBehavior(QAbstractItemView::SelectRows);

    dataLayout->addWidget(stockDataTable);
    leftSplitter->addWidget(stockDataGroup);

    leftSplitter->setStretchFactor(0, 1);  // Stock list
    leftSplitter->setStretchFactor(1, 2);  // Stock data (takes more space)

    leftLayout->addWidget(leftSplitter);
    mainSplitter->addWidget(leftPanel);
}

void MainWindow::setupRightPanel() {
    rightPanel = new QWidget;
    rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(5, 5, 5, 5);

    // Right panel splitter
    rightSplitter = new QSplitter(Qt::Vertical);
    rightSplitter->setChildrenCollapsible(false);

    // Chart group
    chartGroup = new QGroupBox("K线图");
    QVBoxLayout *chartLayout = new QVBoxLayout(chartGroup);

    klineChartWidget = new KLineChartWidget;
    klineChartWidget->setMinimumHeight(400);
    connect(klineChartWidget, &KLineChartWidget::klineHovered,
            this, [this](const StockKLine& kline, const QPointF& price) {
                // 可以在这里显示详细信息
                Q_UNUSED(kline)
                Q_UNUSED(price)
            });
    
    chartLayout->addWidget(klineChartWidget);

    rightSplitter->addWidget(chartGroup);

    // Analysis results group
    analysisGroup = new QGroupBox("分析结果");
    QVBoxLayout *analysisLayout = new QVBoxLayout(analysisGroup);

    analysisTextEdit = new QTextEdit;
    analysisTextEdit->setMinimumHeight(200);
    analysisTextEdit->setPlaceholderText("分析结果将显示在这里...");
    analysisTextEdit->setReadOnly(true);

    analysisLayout->addWidget(analysisTextEdit);
    rightSplitter->addWidget(analysisGroup);

    rightSplitter->setStretchFactor(0, 3);  // Chart area (60%)
    rightSplitter->setStretchFactor(1, 2);  // Analysis area (40%)

    rightLayout->addWidget(rightSplitter);
    mainSplitter->addWidget(rightPanel);
}

void MainWindow::onSearchItemSelected(const QString& text) {
    // 从自动完成中选择项目，解析出股票代码
    QMap<QString, QString> codeMap = searchCompleter->property("codeMap").value<QMap<QString, QString>>();
    QString stockCode = codeMap.value(text);

    qDebug() << "Search item selected:" << text << "code:" << stockCode;

    if (!stockCode.isEmpty()) {
        // 获取完整的股票信息
        StockInfo stockInfo;
        if (dbManager_) {
            stockInfo = dbManager_->getStockByCode(stockCode);
        }

        if (stockInfo.code.isEmpty()) {
            // 如果数据库中没有，从搜索结果中构造
            QStringList parts = text.split(" - ");
            if (parts.size() >= 2) {
                stockInfo.code = stockCode;
                stockInfo.name = parts[1];
                stockInfo.market = stockCode.startsWith("6") || stockCode.startsWith("688") ? "SH" : "SZ";
                stockInfo.type = "stock";
                stockInfo.isActive = true;

                qDebug() << "Constructed stock info:" << stockInfo.code << stockInfo.name << stockInfo.market;

                // 添加到数据库
                if (dbManager_) {
                    DatabaseResult result = dbManager_->addStock(stockInfo);
                    if (result.success) {
                        qDebug() << "Stock added to database successfully";
                    } else {
                        qWarning() << "Failed to add stock to database:" << result.errorMessage;
                    }
                }
            }
        }

        if (!stockInfo.code.isEmpty()) {
            qDebug() << "Adding stock to list:" << stockInfo.code;
            addStockToList(stockInfo);
            searchLineEdit->clear();  // 清空搜索框
        }
    }
}

void MainWindow::onSearchButtonClicked() {
    QString searchText = searchLineEdit->text().trimmed();
    if (searchText.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入股票代码或名称");
        return;
    }

    if (!dataFetcher_) {
        QMessageBox::warning(this, "错误", "数据获取器未初始化");
        return;
    }

    // 执行搜索
    dataFetcher_->searchStock(searchText);
}

void MainWindow::onSearchTextChanged(const QString& text) {
    // 自动完成：延迟搜索
    if (text.length() >= 2) {
        searchTimer_->start();
    } else {
        searchTimer_->stop();
        // 清空自动完成器
        QStringListModel *model = new QStringListModel;
        searchCompleter->setModel(model);
    }
}

void MainWindow::onSearchCompleted(const QVector<StockInfo>& results) {
    // 创建自动完成列表
    QStringList completions;
    QMap<QString, QString> codeMap;  // 显示文本 -> 股票代码

    for (const StockInfo& info : results) {
        QString displayText = QString("%1 - %2").arg(info.code, info.name);
        completions.append(displayText);
        codeMap[displayText] = info.code;
    }

    // 更新自动完成器
    QStringListModel *model = new QStringListModel(completions, this);
    searchCompleter->setModel(model);

    // 存储代码映射到completer中（通过动态属性）
    searchCompleter->setProperty("codeMap", QVariant::fromValue(codeMap));

    if (results.isEmpty()) {
        QMessageBox::information(this, "搜索结果", "未找到匹配的股票");
    }
}

void MainWindow::onStockSelected(QListWidgetItem *item) {
    if (!item) return;

    QString stockCode = item->data(Qt::UserRole).toString();
    if (stockCode.isEmpty()) return;

    qDebug() << "Stock selected:" << stockCode;
    currentStockCode_ = stockCode;

    // Enable action buttons
    refreshButton->setEnabled(true);
    analyzeButton->setEnabled(true);

    // Load stock data
    if (dataFetcher_) {
        qDebug() << "Fetching data for stock:" << stockCode;
        dataFetcher_->fetchStockData(stockCode, FetchStrategy::CacheFirst);
    } else {
        qWarning() << "DataFetcher not available!";
    }
}

void MainWindow::onRefreshDataClicked() {
    if (currentStockCode_.isEmpty()) {
        QMessageBox::warning(this, "提示", "请先选择一只股票");
        return;
    }

    if (!dataFetcher_) {
        QMessageBox::warning(this, "错误", "数据获取器未初始化");
        return;
    }

    // 刷新数据
    refreshButton->setEnabled(false);
    refreshButton->setText("刷新中...");
    dataFetcher_->refreshStockData(currentStockCode_);
}

void MainWindow::onAnalyzeDataClicked() {
    analysisTextEdit->clear();
    analysisTextEdit->append("开始执行平方根分析算法...\n");

    if (!dbManager_) {
        analysisTextEdit->append("错误: 数据库未连接\n");
        return;
    }

    // 获取当前选中的股票
    QListWidgetItem *currentItem = stockListWidget->currentItem();
    if (!currentItem) {
        analysisTextEdit->append("请先选择要分析的股票\n");
        return;
    }

    QString stockCode = currentItem->data(Qt::UserRole).toString();
    if (stockCode.isEmpty()) {
        analysisTextEdit->append("错误: 无法获取股票代码\n");
        return;
    }

    analysisTextEdit->append(QString("分析股票: %1\n").arg(stockCode));

    // 获取股票信息
    StockInfo stockInfo = dbManager_->getStockByCode(stockCode);
    if (stockInfo.code.isEmpty()) {
        analysisTextEdit->append("错误: 找不到股票信息\n");
        return;
    }

    // 获取K线数据
    QVector<StockKLine> klineData = dbManager_->getKLineData(stockCode);
    if (klineData.isEmpty()) {
        analysisTextEdit->append("错误: 没有找到K线数据，请先刷新数据\n");
        return;
    }

    analysisTextEdit->append(QString("加载数据: %1条K线记录\n").arg(klineData.size()));

    // 创建StockData对象
    StockData stockData;
    stockData.setStockInfo(stockInfo);
    stockData.setKLineData(klineData);

    // 执行分析（预测未来30天）
    analysisTextEdit->append("正在执行分析...\n");
    SquareRootAnalysisResult result = analysisEngine_->analyze(stockData, 30);

    // 结果已经在信号处理中显示，这里只是确保有反馈
    analysisTextEdit->append("分析完成\n");
}

void MainWindow::loadStockList() {
    stockListWidget->clear();

    if (!dbManager_) {
        return;
    }

    // Load from database
    QVector<StockInfo> stocks = dbManager_->getAllStocks(true);
    for (const StockInfo& stock : stocks) {
        addStockToList(stock);
    }
}

void MainWindow::addStockToList(const StockInfo& stock) {
    QString displayText = QString("%1 - %2").arg(stock.code, stock.name);
    QListWidgetItem *item = new QListWidgetItem(displayText);
    item->setData(Qt::UserRole, stock.code);
    stockListWidget->addItem(item);
}

void MainWindow::updateStockDataDisplay(const QString &stockCode) {
    if (!dbManager_) {
        return;
    }

    // Load from database
    QVector<StockKLine> klineData = dbManager_->getKLineData(stockCode, QDateTime(), QDateTime(), 50);
    displayKLineData(klineData);
}

void MainWindow::displayKLineData(const QVector<StockKLine>& klineData) {
    stockDataTable->clearContents();
    stockDataTable->setRowCount(0);

    if (klineData.isEmpty()) {
        return;
    }

    // 显示最近的数据（倒序）
    for (int i = klineData.size() - 1; i >= 0; --i) {
        const StockKLine& kline = klineData[i];
        int row = stockDataTable->rowCount();
        stockDataTable->insertRow(row);

        // 创建表格项
        QTableWidgetItem* dateItem = new QTableWidgetItem(kline.dateTime.toString("yyyy-MM-dd"));
        QTableWidgetItem* openItem = new QTableWidgetItem(QString::number(kline.open, 'f', 2));
        QTableWidgetItem* highItem = new QTableWidgetItem(QString::number(kline.high, 'f', 2));
        QTableWidgetItem* lowItem = new QTableWidgetItem(QString::number(kline.low, 'f', 2));
        QTableWidgetItem* closeItem = new QTableWidgetItem(QString::number(kline.close, 'f', 2));
        QTableWidgetItem* volumeItem = new QTableWidgetItem(QString::number(kline.volume, 'f', 0));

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

        // 设置颜色到所有价格相关的列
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

void MainWindow::onStockDataReady(const QString& stockCode, const StockData& data) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    QString normalizedCurrent = normalizeStockCode(currentStockCode_);

    qDebug() << "onStockDataReady called for stock:" << stockCode << "(" << normalizedReceived << ") current:" << currentStockCode_ << "(" << normalizedCurrent << ")";

    if (normalizedReceived != normalizedCurrent) {
        qDebug() << "Stock code mismatch after normalization, ignoring";
        return;
    }

    currentStockData_ = data;

    QVector<StockKLine> klineData = data.getKLineData();
    qDebug() << "Received" << klineData.size() << "K-line records for" << stockCode;

    // Update display
    displayKLineData(klineData);

    // Update chart
    if (klineChartWidget) {
        qDebug() << "Updating K-line chart";
        klineChartWidget->setKLineData(klineData);
    } else {
        qWarning() << "K-line chart widget not available!";
    }
}

void MainWindow::onKLineDataReady(const QString& stockCode, const QVector<StockKLine>& klineData) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    QString normalizedCurrent = normalizeStockCode(currentStockCode_);

    if (normalizedReceived == normalizedCurrent) {
        displayKLineData(klineData);
    }
}

void MainWindow::onDataUpdated(const QString& stockCode) {
    QString normalizedReceived = normalizeStockCode(stockCode);
    QString normalizedCurrent = normalizeStockCode(currentStockCode_);

    if (normalizedReceived == normalizedCurrent) {
        updateStockDataDisplay(stockCode);
    }
    
    // Re-enable refresh button
    refreshButton->setEnabled(true);
    refreshButton->setText("刷新数据");
}

void MainWindow::onFetchError(const QString& errorMessage) {
    QMessageBox::warning(this, "数据获取错误", errorMessage);
    
    // Re-enable refresh button
    refreshButton->setEnabled(true);
    refreshButton->setText("刷新数据");
}
