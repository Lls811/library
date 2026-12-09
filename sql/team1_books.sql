-- ============================================================
-- 队员 1：图书与分类管理（books / kinds / book_copies）
-- 目标数据库：MySQL 8.0（与 src/librarydatabase.cpp 使用同一库 library_mvp）
-- 说明：
--   1. books 表字段与队长现有 LibraryDatabase 完全兼容：
--      id / title / author / category / total / available，额外增加 archived。
--   2. category 保存分类名称（与 kinds.name 对应）。历史数据里可能出现
--      kinds 表中没有登记的分类，Qt 页面会以“未登记”形式兼容显示。
--   3. book_copies 为可选的“实体副本”设计，当前 Qt 客户端以 books 的
--      total / available 汇总字段为准；副本表 + v_book_stock 视图用于记录
--      每册条码、状态和做一致性核对。
-- 执行方式：
--   mysql -uroot -p < sql/team1_books.sql
--   或在 Navicat / MySQL Workbench 中整体执行本文件。
-- ============================================================

SET NAMES utf8mb4;

-- ------------------------------------------------------------
-- 1. 分类表
-- ------------------------------------------------------------
CREATE TABLE IF NOT EXISTS kinds (
    id          INT          NOT NULL AUTO_INCREMENT,
    code        VARCHAR(40)  NOT NULL COMMENT '分类编码，如 CS / LIT',
    name        VARCHAR(80)  NOT NULL COMMENT '分类名称，books.category 与之一致',
    description VARCHAR(255) NOT NULL DEFAULT '' COMMENT '分类说明',
    enabled     TINYINT      NOT NULL DEFAULT 1 COMMENT '1 启用，0 停用',
    created_at  DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at  DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    UNIQUE KEY uk_kinds_code (code),
    UNIQUE KEY uk_kinds_name (name)
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COLLATE = utf8mb4_unicode_ci
  COMMENT = '图书分类（Kinds）';

-- ------------------------------------------------------------
-- 2. 图书表
--    archived = 1 表示已下架：页面默认不显示，但保留历史借阅数据。
-- ------------------------------------------------------------
CREATE TABLE IF NOT EXISTS books (
    id         INT          NOT NULL COMMENT '图书编号，由业务层分配（示例从 1001 开始）',
    title      VARCHAR(200) NOT NULL COMMENT '书名',
    author     VARCHAR(100) NOT NULL DEFAULT '' COMMENT '作者',
    category   VARCHAR(100) NOT NULL DEFAULT '' COMMENT '分类名称，对应 kinds.name',
    total      INT          NOT NULL DEFAULT 0 COMMENT '馆藏总册数',
    available  INT          NOT NULL DEFAULT 0 COMMENT '当前可借册数',
    archived   TINYINT      NOT NULL DEFAULT 0 COMMENT '1 已下架，0 在架',
    created_at DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    KEY idx_books_category (category),
    KEY idx_books_title (title),
    KEY idx_books_archived (archived),
    CONSTRAINT chk_books_stock CHECK (total >= 0 AND available >= 0 AND available <= total)
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COLLATE = utf8mb4_unicode_ci
  COMMENT = '图书（Books）';

-- ------------------------------------------------------------
-- 3. 可选：实体副本表
--    每本书的每一册对应一行，barcode 是馆内条码。
-- ------------------------------------------------------------
CREATE TABLE IF NOT EXISTS book_copies (
    id             INT         NOT NULL AUTO_INCREMENT,
    book_id        INT         NOT NULL COMMENT '所属图书编号',
    copy_no        INT         NOT NULL COMMENT '册号，从 1 开始',
    barcode        VARCHAR(64) NOT NULL COMMENT '馆内条码',
    status         ENUM('available', 'borrowed', 'lost', 'retired')
                               NOT NULL DEFAULT 'available' COMMENT '副本状态',
    shelf_location VARCHAR(60) NOT NULL DEFAULT '' COMMENT '书架位置',
    created_at     DATETIME    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    UNIQUE KEY uk_copy_book_no (book_id, copy_no),
    UNIQUE KEY uk_copy_barcode (barcode),
    KEY idx_copy_status (status),
    CONSTRAINT fk_copy_book FOREIGN KEY (book_id) REFERENCES books (id) ON DELETE CASCADE
) ENGINE = InnoDB DEFAULT CHARSET = utf8mb4 COLLATE = utf8mb4_unicode_ci
  COMMENT = '图书实体副本（可选设计）';

-- ------------------------------------------------------------
-- 4. 测试数据：分类
-- ------------------------------------------------------------
INSERT IGNORE INTO kinds (id, code, name, description, enabled) VALUES
    (1, 'CS',  '计算机', '计算机、软件工程与信息技术', 1),
    (2, 'LIT', '文学',   '小说、散文、诗歌',           1),
    (3, 'HIS', '历史',   '历史、考古与人物传记',       1),
    (4, 'SCI', '科学',   '自然科学与科普读物',         1),
    (5, 'ART', '艺术',   '艺术、设计与音乐',           1),
    (6, 'ECO', '经济',   '经济、金融与管理',           0);

-- ------------------------------------------------------------
-- 5. 测试数据：图书
--    1001 / 1002 计算机，1003 文学，1004 历史，1005 科学，
--    1006 经济（全部借出），1007 艺术（已下架示例）。
-- ------------------------------------------------------------
INSERT IGNORE INTO books (id, title, author, category, total, available, archived) VALUES
    (1001, '软件工程导论',       '张海藩',           '计算机', 10, 8, 0),
    (1002, 'C++ Primer',        'Stanley Lippman', '计算机',  6, 4, 0),
    (1003, '百年孤独',           '加西亚·马尔克斯',  '文学',    5, 5, 0),
    (1004, '人类简史',           '尤瓦尔·赫拉利',    '历史',    4, 2, 0),
    (1005, '时间简史',           '史蒂芬·霍金',      '科学',    3, 3, 0),
    (1006, '经济学原理',         '曼昆',             '经济',    2, 0, 0),
    (1007, '艺术的故事',         '贡布里希',         '艺术',    2, 2, 1);

-- ------------------------------------------------------------
-- 6. 测试数据：实体副本（按 books 的 total / available 生成）
--    available 以内的册为在馆，其余为已借出。
--    示例数据每本书最多 10 册。
-- ------------------------------------------------------------
INSERT IGNORE INTO book_copies (book_id, copy_no, barcode, status, shelf_location)
SELECT b.id,
       n.n,
       CONCAT('BC', b.id, '-', LPAD(n.n, 3, '0')),
       IF(n.n <= b.available, 'available', 'borrowed'),
       CONCAT('A-', LPAD(b.id % 100, 2, '0'), '-', LPAD(n.n, 2, '0'))
FROM books b
JOIN (SELECT 1 AS n UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4
      UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8
      UNION ALL SELECT 9 UNION ALL SELECT 10) AS n
  ON n.n <= b.total;

-- ------------------------------------------------------------
-- 7. 可选：如果决定“以副本表为准”，取消下面触发器的注释。
--    默认不启用，因为当前 Qt 客户端直接维护 books.total / available，
--    两套写入方式同时开启会造成重复计数。
-- ------------------------------------------------------------
-- DROP TRIGGER IF EXISTS trg_book_copies_after_insert;
-- CREATE TRIGGER trg_book_copies_after_insert
-- AFTER INSERT ON book_copies
-- FOR EACH ROW
-- UPDATE books
-- SET total = total + IF(NEW.status <> 'retired', 1, 0),
--     available = available + IF(NEW.status = 'available', 1, 0)
-- WHERE id = NEW.book_id;
--
-- DROP TRIGGER IF EXISTS trg_book_copies_after_update;
-- CREATE TRIGGER trg_book_copies_after_update
-- AFTER UPDATE ON book_copies
-- FOR EACH ROW
-- UPDATE books
-- SET total = total - IF(OLD.status <> 'retired', 1, 0)
--                   + IF(NEW.status <> 'retired', 1, 0),
--     available = available - IF(OLD.status = 'available', 1, 0)
--                           + IF(NEW.status = 'available', 1, 0)
-- WHERE id = NEW.book_id;
--
-- DROP TRIGGER IF EXISTS trg_book_copies_after_delete;
-- CREATE TRIGGER trg_book_copies_after_delete
-- AFTER DELETE ON book_copies
-- FOR EACH ROW
-- UPDATE books
-- SET total = total - IF(OLD.status <> 'retired', 1, 0),
--     available = available - IF(OLD.status = 'available', 1, 0)
-- WHERE id = OLD.book_id;

-- ------------------------------------------------------------
-- 8. 视图：按副本表汇总每本书的总量 / 可借
-- ------------------------------------------------------------
CREATE OR REPLACE VIEW v_book_stock AS
SELECT b.id,
       b.title,
       b.author,
       b.category,
       b.archived,
       b.total                                                       AS total_copies,
       b.available                                                   AS available_copies,
       COUNT(c.id)                                                   AS copy_rows,
       SUM(CASE WHEN c.status = 'available' THEN 1 ELSE 0 END)       AS available_rows
FROM books b
LEFT JOIN book_copies c ON c.book_id = b.id AND c.status <> 'retired'
GROUP BY b.id, b.title, b.author, b.category, b.archived, b.total, b.available;

-- ============================================================
-- 9. 验收查询（可直接执行）
-- ============================================================

-- 9.1 图书总量和可借数量（对应页面底部“在架 N 种 / M 册 · 可借 K 册”）
SELECT COUNT(*)        AS title_count,
       SUM(total)      AS total_copies,
       SUM(available)  AS available_copies,
       SUM(total - available) AS borrowed_copies
FROM books
WHERE archived = 0;

-- 9.2 按分类筛选（页面分类下拉框的“计算机”）
SELECT id, title, author, total, available
FROM books
WHERE archived = 0 AND category = '计算机'
ORDER BY id;

-- 9.3 模糊搜索（书名 / 作者 / 分类 / 编号）
SELECT id, title, author, category
FROM books
WHERE archived = 0
  AND (title LIKE '%工程%' OR author LIKE '%工程%' OR category LIKE '%工程%'
       OR CAST(id AS CHAR) LIKE '%工程%')
ORDER BY id;

-- 9.4 分类列表与每个分类下的图书数量
SELECT k.id, k.code, k.name, k.enabled,
       COUNT(b.id) AS book_titles,
       COALESCE(SUM(b.total), 0) AS book_copies
FROM kinds k
LEFT JOIN books b ON b.category = k.name AND b.archived = 0
GROUP BY k.id, k.code, k.name, k.enabled
ORDER BY k.id;

-- 9.5 副本一致性核对：结果为空表示 books 汇总与 book_copies 一致
SELECT b.id, b.title, b.total, COUNT(c.id) AS copy_rows
FROM books b
LEFT JOIN book_copies c ON c.book_id = b.id AND c.status <> 'retired'
GROUP BY b.id, b.title, b.total
HAVING b.total <> COUNT(c.id);
