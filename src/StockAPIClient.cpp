#include "StockAPIClient.h"
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QEventLoop>
#include <QTimer>
#include <QDebug>
#include <QRegularExpression>
#include <QStringConverter>
#include <QUrlQuery>
#include <QDate>
#include <QTime>
#include <QDateTime>

// API URLs
const QString StockAPIClient::SINA_REALTIME_URL = "http://hq.sinajs.cn/list=";
const QString StockAPIClient::SINA_KLINE_URL = "http://money.finance.sina.com.cn/quotes_service/api/json_v2.php/CN_MarketData.getKLineData";
const QString StockAPIClient::SINA_SEARCH_URL = "http://suggest3.sinajs.cn/suggest/type=&key=";

StockAPIClient::StockAPIClient(QObject *parent)
    : QObject(parent)
    , networkManager_(new QNetworkAccessManager(this))
    , currentReply_(nullptr)
    , timeout_(5000)
{
    connect(networkManager_, &QNetworkAccessManager::finished,
            this, [this](QNetworkReply* reply) {
                // Clean up timer for this reply
                if (replyTimers_.contains(reply)) {
                    QTimer* timer = replyTimers_.take(reply);
                    if (timer) {
                        timer->stop();
                        timer->deleteLater();
                    }
                }
                
                if (reply == currentReply_) {
                    currentReply_ = nullptr;
                }
                reply->deleteLater();
            });
}

StockAPIClient::~StockAPIClient() {
    // Clean up all timers
    for (auto it = replyTimers_.begin(); it != replyTimers_.end(); ++it) {
        QTimer* timer = it.value();
        if (timer) {
            timer->stop();
            timer->deleteLater();
        }
    }
    replyTimers_.clear();
    
    if (currentReply_) {
        currentReply_->abort();
        currentReply_->deleteLater();
    }
}

QString StockAPIClient::formatStockCode(const QString& code) const {
    QString formatted = code.trimmed();
    
    // 如果代码不包含市场前缀，自动添加
    if (formatted.length() == 6) {
        if (formatted.startsWith("6") || formatted.startsWith("688")) {
            return "sh" + formatted;  // 上海：沪市主板(6)和科创板(688)
        } else if (formatted.startsWith("0") || formatted.startsWith("3")) {
            return "sz" + formatted;  // 深圳：深市主板(0)和创业板(3)
        }
    }
    
    // 如果已经有前缀，直接返回
    if (formatted.startsWith("sh") || formatted.startsWith("sz")) {
        return formatted;
    }
    
    return formatted;
}

QNetworkRequest StockAPIClient::createRequest(const QUrl& url) const {
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36");
    request.setRawHeader("Referer", "https://finance.sina.com.cn");
    request.setRawHeader("Accept", "*/*");
    return request;
}

void StockAPIClient::setTimeout(int milliseconds) {
    timeout_ = milliseconds;
}

int StockAPIClient::getTimeout() const {
    return timeout_;
}

QString StockAPIClient::getLastError() const {
    return lastError_;
}

void StockAPIClient::searchStock(const QString& keyword, int limit) {
    if (keyword.isEmpty()) {
        emit errorOccurred("Search keyword cannot be empty", APIStatus::UnknownError);
        return;
    }

    QString encodedKeyword = QUrl::toPercentEncoding(keyword);
    QUrl url(SINA_SEARCH_URL + encodedKeyword);

    qDebug() << "Search URL:" << url.toString();

    QNetworkRequest request = createRequest(url);
    QNetworkReply* reply = networkManager_->get(request);
    currentReply_ = reply;  // Keep for backward compatibility

    connect(reply, &QNetworkReply::finished, this, &StockAPIClient::onSearchFinished);
    connect(reply, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);

    // Create and manage timer for this specific reply
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [reply]() {
        if (reply && reply->isRunning()) {
            reply->abort();
        }
    });
    replyTimers_[reply] = timer;
    timer->start(timeout_);
}

void StockAPIClient::onSearchFinished() {
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    if (reply->error() != QNetworkReply::NoError) {
        handleNetworkError(reply, "searchStock");
        return;
    }

    QByteArray data = reply->readAll();
    qDebug() << "Search response data:" << QString::fromUtf8(data);

    QVector<StockInfo> results = parseSearchResults(data);
    qDebug() << "Parsed" << results.size() << "search results";

    for (const StockInfo& info : results) {
        qDebug() << "Result:" << info.code << info.name << info.market;
    }

    emit searchCompleted(results);
}

QVector<StockInfo> StockAPIClient::parseSearchResults(const QByteArray& data) const {
    QVector<StockInfo> results;
    
    // 新浪搜索API返回格式: var suggestvalue="code1,name1,type1;code2,name2,type2;..."
    QStringDecoder decoder(QStringConverter::Encoding::System);
    QString content = decoder.decode(data);
    
    // 提取suggestvalue的内容
    QRegularExpression re("var\\s+suggestvalue\\s*=\\s*\"([^\"]*)\"");
    QRegularExpressionMatch match = re.match(content);
    
    if (!match.hasMatch()) {
        return results;
    }
    
    QString valueStr = match.captured(1);
    QStringList items = valueStr.split(";", Qt::SkipEmptyParts);
    
    for (const QString& item : items) {
        QStringList parts = item.split(",");
        if (parts.size() >= 4) {  // 至少需要4个字段
            StockInfo info;

            // 新浪搜索API返回格式: "显示名称,类型,纯代码,完整代码,名称,..."
            // parts[0] = 显示名称（可能是中文，不是代码）
            // parts[1] = 类型（如"11"表示股票）
            // parts[2] = 纯代码（如"688657"）
            // parts[3] = 完整代码（如"sh688657"）
            // parts[4] = 股票名称

            // 优先使用完整代码（parts[3]），如果没有则使用纯代码（parts[2]）
            QString fullCode;
            if (parts.size() >= 4 && !parts[3].trimmed().isEmpty()) {
                fullCode = parts[3].trimmed();  // 完整代码，如"sh688657"
            } else if (parts.size() >= 3 && !parts[2].trimmed().isEmpty()) {
                fullCode = parts[2].trimmed();  // 纯代码，如"688657"
            } else {
                // 如果都没有，尝试从parts[0]解析（可能是旧格式）
                fullCode = parts[0].trimmed();
            }

            // 解析代码和市场
            if (fullCode.startsWith("sh")) {
                info.market = "SH";
                info.code = fullCode.mid(2);  // 去掉"sh"前缀
            } else if (fullCode.startsWith("sz")) {
                info.market = "SZ";
                info.code = fullCode.mid(2);  // 去掉"sz"前缀
            } else {
                // 纯数字代码
                info.code = fullCode;
                // 判断市场（纯数字代码）
                if (info.code.startsWith("6") || info.code.startsWith("688")) {
                    info.market = "SH";
                } else if (info.code.startsWith("0") || info.code.startsWith("3")) {
                    info.market = "SZ";
                } else {
                    info.market = "SH";  // 默认上海市场
                }
            }

            // 解析股票名称（优先使用parts[4]，其次parts[0]）
            if (parts.size() >= 5 && !parts[4].trimmed().isEmpty()) {
                info.name = parts[4].trimmed();
            } else if (!parts[0].trimmed().isEmpty()) {
                info.name = parts[0].trimmed();  // 显示名称
            } else {
                info.name = info.code;  // 如果没有名称，使用代码
            }

            info.type = "stock";
            info.isActive = true;

            // 只有当代码有效时才添加结果
            if (!info.code.isEmpty() && info.code != info.name) {
                results.append(info);
            }
        }
    }
    
    return results;
}

void StockAPIClient::getRealtimeQuote(const QString& stockCode) {
    QString formattedCode = formatStockCode(stockCode);
    QUrl url(SINA_REALTIME_URL + formattedCode);
    
    QNetworkRequest request = createRequest(url);
    QNetworkReply* reply = networkManager_->get(request);
    currentReply_ = reply;  // Keep for backward compatibility
    
    connect(reply, &QNetworkReply::finished, this, &StockAPIClient::onRealtimeQuoteFinished);
    connect(reply, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);
    
    // Create and manage timer for this specific reply
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [reply]() {
        if (reply && reply->isRunning()) {
            reply->abort();
        }
    });
    replyTimers_[reply] = timer;
    timer->start(timeout_);
}

void StockAPIClient::onRealtimeQuoteFinished() {
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    if (reply->error() != QNetworkReply::NoError) {
        handleNetworkError(reply, "getRealtimeQuote");
        return;
    }

    QByteArray data = reply->readAll();
    QStringList fields = parseRealtimeData(data);
    
    if (fields.size() < 30) {
        emit errorOccurred("Invalid realtime data format", APIStatus::ParseError);
        return;
    }

    // Extract stock code from URL
    QString urlStr = reply->url().toString();
    QString stockCode;
    QRegularExpression codeRe("list=([a-z]{2}\\d{6})");
    QRegularExpressionMatch codeMatch = codeRe.match(urlStr);
    if (codeMatch.hasMatch()) {
        stockCode = codeMatch.captured(1);
    } else {
        stockCode = "";  // Fallback if cannot extract from URL
    }

    // Parse realtime quote data according to Sina API format:
    // fields[0] = name, fields[1] = open, fields[2] = yesterday_close,
    // fields[3] = current, fields[4] = high, fields[5] = low, ...
    // fields[8] = volume, fields[9] = amount, fields[30] = date, fields[31] = time
    QJsonObject quote;
    quote["code"] = stockCode;
    quote["name"] = fields[0];
    quote["open"] = fields[1].toDouble();
    quote["yesterday_close"] = fields[2].toDouble();
    quote["current"] = fields[3].toDouble();
    quote["high"] = fields[4].toDouble();
    quote["low"] = fields[5].toDouble();
    quote["volume"] = fields[8].toDouble();
    quote["amount"] = fields[9].toDouble();
    if (fields.size() > 31) {
        quote["time"] = fields[30] + " " + fields[31];
    }
    
    emit realtimeQuoteReceived(stockCode, quote);
}

QStringList StockAPIClient::parseRealtimeData(const QByteArray& data) const {
    QStringDecoder decoder(QStringConverter::Encoding::System);
    QString content = decoder.decode(data);
    
    // 格式: var hq_str_sh600000="name,open,yesterday_close,current,high,low,...";
    QRegularExpression re("var\\s+hq_str_\\w+=\"([^\"]*)\"");
    QRegularExpressionMatch match = re.match(content);
    
    if (!match.hasMatch()) {
        return QStringList();
    }
    
    QString dataStr = match.captured(1);
    return dataStr.split(",");
}

void StockAPIClient::getKLineData(const QString& stockCode,
                                 const QDate& startDate,
                                 const QDate& endDate,
                                 int period) {
    QString formattedCode = formatStockCode(stockCode);

    // 构造新浪K线API URL
    // 格式: http://money.finance.sina.com.cn/quotes_service/api/json_v2.php/CN_MarketData.getKLineData?symbol=sh688507&scale=240&ma=no&datalen=100
    // scale: 240=日K, 60=周K, 30=月K
    // datalen: 数据条数（不是天数），一年约250个交易日
    
    int datalen = 100;  // 默认值
    
    if (startDate.isValid() && endDate.isValid()) {
        // 计算日期范围
        int days = startDate.daysTo(endDate);
        
        // 对于日K线，一年约250个交易日
        // 对于周K线，一年约52周
        // 对于月K线，一年12个月
        if (period == 0) {
            // 日K线：按交易日计算（约250个交易日/年）
            datalen = qMin(500, qMax(100, static_cast<int>(days * 250.0 / 365.0 + 50)));  // 加50作为缓冲
        } else if (period == 1) {
            // 周K线：一年约52周
            datalen = qMin(200, qMax(50, static_cast<int>(days / 7.0 + 10)));
        } else {
            // 月K线：一年12个月
            datalen = qMin(100, qMax(20, static_cast<int>(days / 30.0 + 5)));
        }
    } else if (startDate.isValid()) {
        // 只有开始日期，计算到当前日期
        QDate actualEndDate = endDate.isValid() ? endDate : QDate::currentDate();
        int days = startDate.daysTo(actualEndDate);
        
        if (period == 0) {
            datalen = qMin(500, qMax(100, static_cast<int>(days * 250.0 / 365.0 + 50)));
        } else if (period == 1) {
            datalen = qMin(200, qMax(50, static_cast<int>(days / 7.0 + 10)));
        } else {
            datalen = qMin(100, qMax(20, static_cast<int>(days / 30.0 + 5)));
        }
    }
    
    // 如果请求一年的数据，直接设置为250（日K线）
    if (startDate.isValid() && endDate.isValid()) {
        int days = startDate.daysTo(endDate);
        if (days >= 360 && days <= 370 && period == 0) {
            datalen = 250;  // 一年约250个交易日
        }
    }
    
    QString urlStr = QString("%1?symbol=%2&scale=%3&ma=no&datalen=%4")
                     .arg(SINA_KLINE_URL)
                     .arg(formattedCode)
                     .arg(period == 0 ? 240 : (period == 1 ? 60 : 30))
                     .arg(datalen);

    QUrl url(urlStr);
    qDebug() << "K-line API URL:" << url.toString();
    qDebug() << "Requesting" << datalen << "records for period" << period;

    QNetworkRequest request = createRequest(url);
    QNetworkReply* reply = networkManager_->get(request);
    currentReply_ = reply;  // Keep for backward compatibility

    connect(reply, &QNetworkReply::finished, this, &StockAPIClient::onKLineDataFinished);
    connect(reply, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);

    // Create and manage timer for this specific reply
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [reply]() {
        if (reply && reply->isRunning()) {
            reply->abort();
        }
    });
    replyTimers_[reply] = timer;
    timer->start(timeout_);
}

void StockAPIClient::getMinuteData(const QString& stockCode) {
    QString formattedCode = formatStockCode(stockCode);
    
    // 新浪分时数据API：使用5分钟K线数据作为分时数据
    // scale=5 表示5分钟K线，datalen=240表示获取240条数据（约2天的5分钟数据，当天约48条）
    QString urlStr = QString("%1?symbol=%2&scale=5&ma=no&datalen=240")
                     .arg(SINA_KLINE_URL)
                     .arg(formattedCode);
    
    QUrl url(urlStr);
    qDebug() << "Minute data API URL:" << url.toString();
    
    QNetworkRequest request = createRequest(url);
    QNetworkReply* reply = networkManager_->get(request);
    currentReply_ = reply;  // Keep for backward compatibility
    
    connect(reply, &QNetworkReply::finished, this, &StockAPIClient::onMinuteDataFinished);
    connect(reply, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);

    // Create and manage timer for this specific reply
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [reply]() {
        if (reply && reply->isRunning()) {
            reply->abort();
        }
    });
    replyTimers_[reply] = timer;
    timer->start(timeout_);
}

void StockAPIClient::onKLineDataFinished() {
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    if (reply->error() != QNetworkReply::NoError) {
        handleNetworkError(reply, "getKLineData");
        return;
    }

    QByteArray data = reply->readAll();
    qDebug() << "K-line raw data:" << QString::fromUtf8(data.left(200)) << "...";

    QVector<StockKLine> klineData = parseKLineData(data);

    qDebug() << "Parsed" << klineData.size() << "K-line records";
    if (!klineData.isEmpty()) {
        const StockKLine& first = klineData.first();
        qDebug() << "First record sample:" << first.dateTime.toString()
                 << "O:" << first.open << "H:" << first.high << "L:" << first.low << "C:" << first.close;
    }

    // 从URL中提取股票代码
    QString urlStr = reply->url().toString();
    QUrlQuery query(reply->url());
    QString code = query.queryItemValue("symbol");

    emit klineDataReceived(code, klineData);
}

void StockAPIClient::onMinuteDataFinished() {
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    
    if (reply->error() != QNetworkReply::NoError) {
        handleNetworkError(reply, "getMinuteData");
        return;
    }
    
    QByteArray data = reply->readAll();
    qDebug() << "Minute data raw:" << QString::fromUtf8(data.left(200)) << "...";
    
    QVector<StockKLine> minuteData = parseKLineData(data);
    
    // 过滤出当天的数据
    QDate today = QDate::currentDate();
    QVector<StockKLine> todayData;
    for (const StockKLine& kline : minuteData) {
        if (kline.dateTime.date() == today) {
            todayData.append(kline);
        }
    }
    
    qDebug() << "Parsed" << todayData.size() << "minute records for today";
    
    // 从URL中提取股票代码
    QUrlQuery query(reply->url());
    QString code = query.queryItemValue("symbol");
    
    emit minuteDataReceived(code, todayData);
}

QVector<StockKLine> StockAPIClient::parseKLineData(const QByteArray& data) const {
    QVector<StockKLine> klineData;

    QStringDecoder decoder(QStringConverter::Encoding::System);
    QString content = decoder.decode(data);
    qDebug() << "Raw K-line data:" << content.left(500);

    // 尝试JSON格式解析
    QJsonParseError jsonError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &jsonError);

    if (jsonError.error == QJsonParseError::NoError) {
        qDebug() << "Parsing as JSON format";
        QJsonArray array = doc.array();
        qDebug() << "JSON array size:" << array.size();

        for (int i = 0; i < array.size(); ++i) {
            QJsonObject obj = array[i].toObject();
            qDebug() << "Processing record" << i << ":" << obj;

            StockKLine kline;

            // 尝试多种日期字段名
            QString dateStr = obj["day"].toString();
            if (dateStr.isEmpty()) {
                dateStr = obj["date"].toString();
            }
            QDate date = QDate::fromString(dateStr, "yyyy-MM-dd");
            if (date.isValid()) {
                kline.dateTime = QDateTime(date, QTime(15, 0, 0));  // 设置为收盘时间15:00
            } else {
                qWarning() << "Invalid date string:" << dateStr;
                continue;  // 跳过无效日期的记录
            }

            // 新浪API返回的价格是字符串格式，需要手动转换
            kline.open = obj["open"].toString().toDouble();
            kline.high = obj["high"].toString().toDouble();
            kline.low = obj["low"].toString().toDouble();
            kline.close = obj["close"].toString().toDouble();

            // 如果标准字段名没数据，尝试简写字段名（也可能是字符串）
            if (kline.open == 0 && kline.high == 0 && kline.low == 0 && kline.close == 0) {
                kline.open = obj["o"].toString().toDouble();
                kline.high = obj["h"].toString().toDouble();
                kline.low = obj["l"].toString().toDouble();
                kline.close = obj["c"].toString().toDouble();
            }

            kline.volume = obj["volume"].toString().toDouble();
            kline.amount = obj["amount"].toString().toDouble();

            qDebug() << "Parsed kline:" << dateStr << "O:" << kline.open << "H:" << kline.high
                     << "L:" << kline.low << "C:" << kline.close << "V:" << kline.volume;

            if (kline.dateTime.isValid() && (kline.open > 0 || kline.high > 0 || kline.low > 0 || kline.close > 0)) {
                klineData.append(kline);
            } else {
                qWarning() << "Invalid kline data, skipping:" << dateStr;
            }
        }
    } else {
        qWarning() << "Failed to parse as JSON:" << jsonError.errorString();
        qWarning() << "Data content:" << content.left(200);
    }

    qDebug() << "Final parsed" << klineData.size() << "K-line records";
    return klineData;
}

void StockAPIClient::getStockInfo(const QString& stockCode) {
    // 通过实时行情获取基本信息
    getRealtimeQuote(stockCode);
}

void StockAPIClient::onStockInfoFinished() {
    // 处理股票信息
    onRealtimeQuoteFinished();
}

void StockAPIClient::getBatchRealtimeQuotes(const QStringList& stockCodes) {
    if (stockCodes.isEmpty()) {
        emit errorOccurred("Stock code list is empty", APIStatus::UnknownError);
        return;
    }

    QStringList formattedCodes;
    for (const QString& code : stockCodes) {
        formattedCodes.append(formatStockCode(code));
    }
    
    QString codesStr = formattedCodes.join(",");
    QUrl url(SINA_REALTIME_URL + codesStr);
    
    QNetworkRequest request = createRequest(url);
    QNetworkReply* reply = networkManager_->get(request);
    currentReply_ = reply;  // Keep for backward compatibility
    
    connect(reply, &QNetworkReply::finished, this, &StockAPIClient::onBatchQuotesFinished);
    connect(reply, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);

    // Create and manage timer for this specific reply
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [reply]() {
        if (reply && reply->isRunning()) {
            reply->abort();
        }
    });
    replyTimers_[reply] = timer;
    timer->start(timeout_);
}

void StockAPIClient::onBatchQuotesFinished() {
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    if (reply->error() != QNetworkReply::NoError) {
        handleNetworkError(reply, "getBatchRealtimeQuotes");
        return;
    }

    QByteArray data = reply->readAll();
    QStringDecoder decoder(QStringConverter::Encoding::System);
    QString content = decoder.decode(data);
    
    QJsonObject quotes;
    QRegularExpression re("var\\s+hq_str_(\\w+)=\"([^\"]*)\"");
    QRegularExpressionMatchIterator i = re.globalMatch(content);
    
    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        QString code = match.captured(1);
        QString dataStr = match.captured(2);
        QStringList fields = dataStr.split(",");
        
        if (fields.size() >= 30) {
            QJsonObject quote;
            quote["code"] = code;
            quote["name"] = fields[0];
            quote["current"] = fields[3].toDouble();
            quote["change"] = fields[3].toDouble() - fields[2].toDouble();
            quote["changePercent"] = (fields[3].toDouble() - fields[2].toDouble()) / fields[2].toDouble() * 100.0;
            quote["volume"] = fields[8].toDouble();
            quote["amount"] = fields[9].toDouble();
            
            quotes[code] = quote;
        }
    }
    
    emit batchQuotesReceived(quotes);
}

void StockAPIClient::onNetworkError(QNetworkReply::NetworkError error) {
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    
    QString errorMsg = reply->errorString();
    lastError_ = errorMsg;
    
    APIStatus status = APIStatus::NetworkError;
    if (error == QNetworkReply::TimeoutError) {
        errorMsg = "Request timeout";
        status = APIStatus::RateLimited;
    }
    
    emit errorOccurred(errorMsg, status);
}

void StockAPIClient::handleNetworkError(QNetworkReply* reply, const QString& context) {
    QString errorMsg = QString("%1 failed: %2").arg(context, reply->errorString());
    lastError_ = errorMsg;
    
    APIStatus status = APIStatus::NetworkError;
    if (reply->error() == QNetworkReply::TimeoutError) {
        status = APIStatus::RateLimited;
    }
    
    emit errorOccurred(errorMsg, status);
}
