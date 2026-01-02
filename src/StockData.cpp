#include "StockData.h"
#include <QDebug>
#include <algorithm>

// StockKLine 实现
StockKLine StockKLine::fromJson(const QJsonObject& obj) {
    StockKLine kline;
    kline.dateTime = QDateTime::fromString(obj["datetime"].toString(), Qt::ISODate);
    kline.open = obj["open"].toDouble();
    kline.high = obj["high"].toDouble();
    kline.low = obj["low"].toDouble();
    kline.close = obj["close"].toDouble();
    kline.volume = obj["volume"].toDouble();
    kline.amount = obj["amount"].toDouble();
    return kline;
}

QJsonObject StockKLine::toJson() const {
    QJsonObject obj;
    obj["datetime"] = dateTime.toString(Qt::ISODate);
    obj["open"] = open;
    obj["high"] = high;
    obj["low"] = low;
    obj["close"] = close;
    obj["volume"] = volume;
    obj["amount"] = amount;
    return obj;
}

// StockInfo 实现
StockInfo StockInfo::fromJson(const QJsonObject& obj) {
    StockInfo info;
    info.code = obj["code"].toString();
    info.name = obj["name"].toString();
    info.market = obj["market"].toString();
    info.type = obj["type"].toString();
    info.sector = obj["sector"].toString();
    info.isActive = obj["isActive"].toBool(true);
    return info;
}

QJsonObject StockInfo::toJson() const {
    QJsonObject obj;
    obj["code"] = code;
    obj["name"] = name;
    obj["market"] = market;
    obj["type"] = type;
    obj["sector"] = sector;
    obj["isActive"] = isActive;
    return obj;
}

QString StockInfo::fullCode() const {
    if (market.isEmpty()) {
        // 尝试从代码前缀推断市场
        if (code.startsWith("6") || code.startsWith("688")) {
            return "sh" + code;  // 上海：沪市主板(6)和科创板(688)
        } else if (code.startsWith("0") || code.startsWith("3")) {
            return "sz" + code;  // 深圳：深市主板(0)和创业板(3)
        }
        return code;
    }

    QString marketPrefix = market.toLower();
    if (marketPrefix == "shanghai" || marketPrefix == "上海") {
        return "sh" + code;
    } else if (marketPrefix == "shenzhen" || marketPrefix == "深圳") {
        return "sz" + code;
    }

    return marketPrefix + code;
}

// AnalysisResult 实现
AnalysisResult AnalysisResult::fromJson(const QJsonObject& obj) {
    AnalysisResult result;
    result.stockCode = obj["stockCode"].toString();
    result.analysisTime = QDateTime::fromString(obj["analysisTime"].toString(), Qt::ISODate);
    result.algorithm = obj["algorithm"].toString();
    result.analysisDate = QDate::fromString(obj["analysisDate"].toString(), "yyyy-MM-dd");
    result.parameters = obj["parameters"].toObject();
    result.results = obj["results"].toObject();
    result.description = obj["description"].toString();
    result.confidence = obj["confidence"].toDouble();
    return result;
}

QJsonObject AnalysisResult::toJson() const {
    QJsonObject obj;
    obj["stockCode"] = stockCode;
    obj["analysisTime"] = analysisTime.toString(Qt::ISODate);
    obj["algorithm"] = algorithm;
    obj["analysisDate"] = analysisDate.toString("yyyy-MM-dd");
    obj["parameters"] = parameters;
    obj["results"] = results;
    obj["description"] = description;
    obj["confidence"] = confidence;
    return obj;
}

// StockData 实现
StockData::StockData() : isValid_(false) {
}

StockData::~StockData() {
}

void StockData::setStockInfo(const StockInfo& info) {
    stockInfo_ = info;
    isValid_ = !info.code.isEmpty() && !info.name.isEmpty();
}

StockInfo StockData::getStockInfo() const {
    return stockInfo_;
}

bool StockData::hasStockInfo() const {
    return !stockInfo_.code.isEmpty();
}

void StockData::setKLineData(const QVector<StockKLine>& data) {
    klineData_ = data;
    // 按时间排序
    std::sort(klineData_.begin(), klineData_.end(),
              [](const StockKLine& a, const StockKLine& b) {
                  return a.dateTime < b.dateTime;
              });
}

void StockData::addKLineData(const StockKLine& kline) {
    // 检查是否已存在相同时间的数据
    auto it = std::find_if(klineData_.begin(), klineData_.end(),
                          [kline](const StockKLine& existing) {
                              return existing.dateTime == kline.dateTime;
                          });

    if (it != klineData_.end()) {
        *it = kline;  // 更新现有数据
    } else {
        klineData_.append(kline);
        // 保持排序
        std::sort(klineData_.begin(), klineData_.end(),
                  [](const StockKLine& a, const StockKLine& b) {
                      return a.dateTime < b.dateTime;
                  });
    }
}

void StockData::clearKLineData() {
    klineData_.clear();
}

const QVector<StockKLine>& StockData::getKLineData() const {
    return klineData_;
}

int StockData::getKLineCount() const {
    return klineData_.size();
}

QVector<StockKLine> StockData::getKLineDataInRange(const QDateTime& start, const QDateTime& end) const {
    QVector<StockKLine> result;
    for (const auto& kline : klineData_) {
        if (kline.dateTime >= start && kline.dateTime <= end) {
            result.append(kline);
        }
    }
    return result;
}

double StockData::getLatestPrice() const {
    if (klineData_.isEmpty()) return 0.0;
    return klineData_.last().close;
}

double StockData::getChangePercent() const {
    if (klineData_.size() < 2) return 0.0;
    const auto& latest = klineData_.last();
    const auto& prev = klineData_[klineData_.size() - 2];
    if (prev.close == 0) return 0.0;
    return (latest.close - prev.close) / prev.close * 100.0;
}

QDateTime StockData::getLatestTime() const {
    if (klineData_.isEmpty()) return QDateTime();
    return klineData_.last().dateTime;
}

bool StockData::isValid() const {
    return isValid_ && !klineData_.isEmpty();
}

QString StockData::validateData() const {
    QStringList errors;

    if (stockInfo_.code.isEmpty()) {
        errors << "股票代码为空";
    }
    if (stockInfo_.name.isEmpty()) {
        errors << "股票名称为空";
    }
    if (klineData_.isEmpty()) {
        errors << "没有K线数据";
    }

    for (int i = 0; i < klineData_.size(); ++i) {
        const auto& kline = klineData_[i];
        if (kline.open < 0 || kline.high < 0 || kline.low < 0 || kline.close < 0) {
            errors << QString("第%1条K线数据价格为负数").arg(i + 1);
        }
        if (kline.high < kline.low) {
            errors << QString("第%1条K线数据最高价低于最低价").arg(i + 1);
        }
    }

    return errors.join("; ");
}

QJsonObject StockData::toJson() const {
    QJsonObject obj;
    obj["stockInfo"] = stockInfo_.toJson();

    QJsonArray klineArray;
    for (const auto& kline : klineData_) {
        klineArray.append(kline.toJson());
    }
    obj["klineData"] = klineArray;

    return obj;
}

bool StockData::fromJson(const QJsonObject& obj) {
    try {
        stockInfo_ = StockInfo::fromJson(obj["stockInfo"].toObject());

        klineData_.clear();
        QJsonArray klineArray = obj["klineData"].toArray();
        for (const auto& item : klineArray) {
            klineData_.append(StockKLine::fromJson(item.toObject()));
        }

        isValid_ = !stockInfo_.code.isEmpty() && !klineData_.isEmpty();
        return true;
    } catch (const std::exception& e) {
        qWarning() << "Failed to parse StockData from JSON:" << e.what();
        return false;
    }
}

double StockData::getMaxPrice() const {
    if (klineData_.isEmpty()) return 0.0;
    double maxPrice = 0.0;
    for (const auto& kline : klineData_) {
        maxPrice = qMax(maxPrice, kline.high);
    }
    return maxPrice;
}

double StockData::getMinPrice() const {
    if (klineData_.isEmpty()) return 0.0;
    double minPrice = std::numeric_limits<double>::max();
    for (const auto& kline : klineData_) {
        minPrice = qMin(minPrice, kline.low);
    }
    return minPrice == std::numeric_limits<double>::max() ? 0.0 : minPrice;
}

double StockData::getAvgVolume() const {
    if (klineData_.isEmpty()) return 0.0;
    double totalVolume = 0.0;
    for (const auto& kline : klineData_) {
        totalVolume += kline.volume;
    }
    return totalVolume / klineData_.size();
}

QDateTime StockData::getDataStartTime() const {
    if (klineData_.isEmpty()) return QDateTime();
    return klineData_.first().dateTime;
}

QDateTime StockData::getDataEndTime() const {
    if (klineData_.isEmpty()) return QDateTime();
    return klineData_.last().dateTime;
}
