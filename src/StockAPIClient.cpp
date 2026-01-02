#include "StockAPIClient.h"
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QEventLoop>
#include <QTimer>
#include <QDebug>
#include <QRegularExpression>
#include <QStringConverter>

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
                if (reply == currentReply_) {
                    currentReply_ = nullptr;
                }
                reply->deleteLater();
            });
}

StockAPIClient::~StockAPIClient() {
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
    currentReply_ = networkManager_->get(request);

    connect(currentReply_, &QNetworkReply::finished, this, &StockAPIClient::onSearchFinished);
    connect(currentReply_, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);

    QTimer::singleShot(timeout_, currentReply_, &QNetworkReply::abort);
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
        if (parts.size() >= 7) {  // 确保有足够的字段
            StockInfo info;

            // 解析代码和市场
            QString fullCode = parts[0].trimmed();
            if (fullCode.startsWith("sh")) {
                info.market = "SH";
                info.code = fullCode.mid(2);  // 去掉"sh"前缀
            } else if (fullCode.startsWith("sz")) {
                info.market = "SZ";
                info.code = fullCode.mid(2);  // 去掉"sz"前缀
            } else {
                info.code = fullCode;
                // 判断市场（纯数字代码）
                if (info.code.startsWith("6") || info.code.startsWith("688")) {
                    info.market = "SH";
                } else if (info.code.startsWith("0") || info.code.startsWith("3")) {
                    info.market = "SZ";
                }
            }

            // 解析股票名称（parts[4]或parts[6]通常包含名称）
            if (!parts[4].trimmed().isEmpty()) {
                info.name = parts[4].trimmed();
            } else if (!parts[6].trimmed().isEmpty()) {
                info.name = parts[6].trimmed();
            } else {
                info.name = parts[1].trimmed();  // 备用
            }

            info.type = "stock";
            info.isActive = true;

            results.append(info);
        }
    }
    
    return results;
}

void StockAPIClient::getRealtimeQuote(const QString& stockCode) {
    QString formattedCode = formatStockCode(stockCode);
    QUrl url(SINA_REALTIME_URL + formattedCode);
    
    QNetworkRequest request = createRequest(url);
    currentReply_ = networkManager_->get(request);
    
    connect(currentReply_, &QNetworkReply::finished, this, &StockAPIClient::onRealtimeQuoteFinished);
    connect(currentReply_, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);
    
    QTimer::singleShot(timeout_, currentReply_, &QNetworkReply::abort);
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

    // 解析实时行情数据
    QJsonObject quote;
    quote["code"] = fields[0];
    quote["name"] = fields[1];
    quote["open"] = fields[1].toDouble();
    quote["yesterday_close"] = fields[2].toDouble();
    quote["current"] = fields[3].toDouble();
    quote["high"] = fields[4].toDouble();
    quote["low"] = fields[5].toDouble();
    quote["volume"] = fields[8].toDouble();
    quote["amount"] = fields[9].toDouble();
    quote["time"] = fields[30] + " " + fields[31];
    
    emit realtimeQuoteReceived(fields[0], quote);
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
    QString urlStr = QString("%1?symbol=%2&scale=%3&ma=no&datalen=%4")
                     .arg(SINA_KLINE_URL)
                     .arg(formattedCode)
                     .arg(period == 0 ? 240 : (period == 1 ? 60 : 30))
                     .arg(startDate.isValid() ? QString::number(startDate.daysTo(endDate.isValid() ? endDate : QDate::currentDate())) : "100");

    QUrl url(urlStr);
    qDebug() << "K-line API URL:" << url.toString();

    QNetworkRequest request = createRequest(url);
    currentReply_ = networkManager_->get(request);

    connect(currentReply_, &QNetworkReply::finished, this, &StockAPIClient::onKLineDataFinished);
    connect(currentReply_, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);

    QTimer::singleShot(timeout_, currentReply_, &QNetworkReply::abort);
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
            kline.dateTime = QDateTime::fromString(dateStr, "yyyy-MM-dd");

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
    currentReply_ = networkManager_->get(request);
    
    connect(currentReply_, &QNetworkReply::finished, this, &StockAPIClient::onBatchQuotesFinished);
    connect(currentReply_, QOverload<QNetworkReply::NetworkError>::of(&QNetworkReply::errorOccurred),
            this, &StockAPIClient::onNetworkError);
    
    QTimer::singleShot(timeout_, currentReply_, &QNetworkReply::abort);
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
