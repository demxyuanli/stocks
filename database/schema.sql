-- 中国股票分析数据库模式
-- 版本: 1.0
-- 日期: 2024-01-01

-- 启用外键约束
PRAGMA foreign_keys = ON;

-- ===========================================
-- 股票基本信息表
-- 存储用户添加的股票列表
-- ===========================================
CREATE TABLE IF NOT EXISTS stocks (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    code TEXT NOT NULL UNIQUE,           -- 股票代码 (如: 000001, 600000)
    name TEXT NOT NULL,                  -- 股票名称 (如: 平安银行, 浦发银行)
    market TEXT NOT NULL,                -- 市场 (SH: 上海, SZ: 深圳)
    type TEXT DEFAULT 'stock',           -- 类型 (stock: 股票, index: 指数)
    sector TEXT,                         -- 板块/行业
    is_active BOOLEAN DEFAULT 1,         -- 是否活跃
    added_time DATETIME DEFAULT CURRENT_TIMESTAMP,  -- 添加时间
    last_update DATETIME DEFAULT CURRENT_TIMESTAMP, -- 最后更新时间

    -- 约束
    CHECK (length(code) >= 5),
    CHECK (market IN ('SH', 'SZ', 'HK')),
    CHECK (type IN ('stock', 'index', 'fund'))
);

-- 为常用查询创建索引
CREATE INDEX IF NOT EXISTS idx_stocks_code ON stocks(code);
CREATE INDEX IF NOT EXISTS idx_stocks_market ON stocks(market);
CREATE INDEX IF NOT EXISTS idx_stocks_active ON stocks(is_active);

-- ===========================================
-- 股票K线数据表
-- 存储日K线历史数据
-- ===========================================
CREATE TABLE IF NOT EXISTS stock_kline_daily (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    stock_id INTEGER NOT NULL,           -- 关联股票ID
    trade_date DATE NOT NULL,            -- 交易日期 (YYYY-MM-DD)
    open_price REAL NOT NULL,            -- 开盘价
    high_price REAL NOT NULL,            -- 最高价
    low_price REAL NOT NULL,             -- 最低价
    close_price REAL NOT NULL,           -- 收盘价
    volume INTEGER NOT NULL,             -- 成交量 (手)
    amount REAL,                         -- 成交额 (元)
    turnover_rate REAL,                  -- 换手率 (%)
    created_time DATETIME DEFAULT CURRENT_TIMESTAMP, -- 创建时间
    updated_time DATETIME DEFAULT CURRENT_TIMESTAMP, -- 更新时间

    -- 外键约束
    FOREIGN KEY (stock_id) REFERENCES stocks(id) ON DELETE CASCADE,

    -- 约束
    CHECK (open_price >= 0),
    CHECK (high_price >= 0),
    CHECK (low_price >= 0),
    CHECK (close_price >= 0),
    CHECK (volume >= 0),
    CHECK (amount >= 0),

    -- 唯一约束：同一股票同一天只能有一条记录
    UNIQUE(stock_id, trade_date)
);

-- 为K线数据创建索引（优化查询性能）
CREATE INDEX IF NOT EXISTS idx_kline_stock_date ON stock_kline_daily(stock_id, trade_date);
CREATE INDEX IF NOT EXISTS idx_kline_date ON stock_kline_daily(trade_date);
CREATE INDEX IF NOT EXISTS idx_kline_stock ON stock_kline_daily(stock_id);

-- ===========================================
-- 股票分析结果表
-- 存储各类技术分析结果
-- ===========================================
CREATE TABLE IF NOT EXISTS analysis_results (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    stock_id INTEGER NOT NULL,           -- 关联股票ID
    algorithm TEXT NOT NULL,             -- 算法名称 (square_root, macd, rsi等)
    analysis_date DATE NOT NULL,         -- 分析日期
    parameters TEXT,                     -- 算法参数 (JSON格式)
    results TEXT NOT NULL,               -- 分析结果 (JSON格式)
    description TEXT,                    -- 结果描述
    confidence REAL,                     -- 置信度 (0.0-1.0)
    created_time DATETIME DEFAULT CURRENT_TIMESTAMP, -- 创建时间

    -- 外键约束
    FOREIGN KEY (stock_id) REFERENCES stocks(id) ON DELETE CASCADE,

    -- 约束
    CHECK (confidence >= 0.0 AND confidence <= 1.0),
    CHECK (length(algorithm) > 0)
);

-- 为分析结果创建索引
CREATE INDEX IF NOT EXISTS idx_analysis_stock_algo ON analysis_results(stock_id, algorithm);
CREATE INDEX IF NOT EXISTS idx_analysis_date ON analysis_results(analysis_date);
CREATE INDEX IF NOT EXISTS idx_analysis_stock ON analysis_results(stock_id);

-- ===========================================
-- 系统配置表
-- 存储应用程序配置信息
-- ===========================================
CREATE TABLE IF NOT EXISTS app_config (
    key TEXT PRIMARY KEY,                -- 配置键
    value TEXT,                          -- 配置值
    description TEXT,                    -- 配置描述
    updated_time DATETIME DEFAULT CURRENT_TIMESTAMP
);

-- 插入默认配置
INSERT OR IGNORE INTO app_config (key, value, description) VALUES
('database_version', '1.0', '数据库版本'),
('last_sync_time', NULL, '最后数据同步时间'),
('api_timeout', '5000', 'API请求超时时间(毫秒)'),
('cache_days', '30', '数据缓存天数'),
('auto_refresh', '1', '是否自动刷新数据');

-- ===========================================
-- 数据同步记录表
-- 记录数据同步历史
-- ===========================================
CREATE TABLE IF NOT EXISTS sync_history (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    stock_id INTEGER,                    -- 同步的股票ID (NULL表示全量同步)
    sync_type TEXT NOT NULL,             -- 同步类型 (daily_kline, analysis等)
    start_date DATE,                     -- 同步开始日期
    end_date DATE,                       -- 同步结束日期
    records_count INTEGER DEFAULT 0,     -- 同步记录数
    status TEXT DEFAULT 'success',       -- 同步状态 (success, failed, partial)
    error_message TEXT,                  -- 错误信息
    sync_time DATETIME DEFAULT CURRENT_TIMESTAMP, -- 同步时间
    duration_ms INTEGER,                 -- 耗时(毫秒)

    -- 外键约束
    FOREIGN KEY (stock_id) REFERENCES stocks(id) ON DELETE SET NULL,

    -- 约束
    CHECK (sync_type IN ('daily_kline', 'analysis', 'full_sync')),
    CHECK (status IN ('success', 'failed', 'partial')),
    CHECK (duration_ms >= 0)
);

-- 为同步历史创建索引
CREATE INDEX IF NOT EXISTS idx_sync_stock ON sync_history(stock_id);
CREATE INDEX IF NOT EXISTS idx_sync_time ON sync_history(sync_time);
CREATE INDEX IF NOT EXISTS idx_sync_type ON sync_history(sync_type);

-- ===========================================
-- 视图：股票最新数据视图
-- ===========================================
CREATE VIEW IF NOT EXISTS stock_latest_data AS
SELECT
    s.id,
    s.code,
    s.name,
    s.market,
    k.trade_date,
    k.close_price as latest_price,
    k.volume as latest_volume,
    k.updated_time
FROM stocks s
LEFT JOIN stock_kline_daily k ON s.id = k.stock_id
WHERE k.trade_date = (
    SELECT MAX(trade_date)
    FROM stock_kline_daily
    WHERE stock_id = s.id
)
ORDER BY s.code;

-- ===========================================
-- 视图：股票分析汇总视图
-- ===========================================
CREATE VIEW IF NOT EXISTS stock_analysis_summary AS
SELECT
    s.code,
    s.name,
    COUNT(a.id) as analysis_count,
    MAX(a.analysis_date) as last_analysis_date,
    AVG(a.confidence) as avg_confidence
FROM stocks s
LEFT JOIN analysis_results a ON s.id = a.stock_id
GROUP BY s.id, s.code, s.name
ORDER BY s.code;

-- ===========================================
-- 触发器：自动更新时间戳
-- ===========================================

-- 更新stocks表的last_update时间戳
CREATE TRIGGER IF NOT EXISTS update_stocks_timestamp
    AFTER UPDATE ON stocks
BEGIN
    UPDATE stocks SET updated_time = CURRENT_TIMESTAMP WHERE id = NEW.id;
END;

-- 更新stock_kline_daily表的updated_time时间戳
CREATE TRIGGER IF NOT EXISTS update_kline_timestamp
    AFTER UPDATE ON stock_kline_daily
BEGIN
    UPDATE stock_kline_daily SET updated_time = CURRENT_TIMESTAMP WHERE id = NEW.id;
END;

-- ===========================================
-- 数据库初始化完成标记
-- ===========================================
INSERT OR IGNORE INTO app_config (key, value, description) VALUES
('schema_initialized', 'true', '数据库模式初始化完成标记');


