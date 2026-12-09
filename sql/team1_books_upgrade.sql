-- ============================================================
-- 旧库升级脚本：为已经存在的 books 表补充“下架”字段
-- 仅在数据库里已经有旧版 books 表（没有 archived 列）时执行。
--
-- 先检查字段是否存在：
--   SHOW COLUMNS FROM books LIKE 'archived';
-- 如果没有结果，再执行下面的 ALTER。
-- ============================================================

ALTER TABLE books
    ADD COLUMN archived TINYINT NOT NULL DEFAULT 0
        COMMENT '1 已下架，0 在架' AFTER available,
    ADD KEY idx_books_archived (archived);

-- 说明：
--   1. MySQL 8.0 的 ADD COLUMN 不支持 IF NOT EXISTS，重复执行会报
--      “Duplicate column name 'archived'”，属于预期行为。
--   2. 如果 books 表还不存在，直接执行 sql/team1_books.sql 即可，
--      不需要运行本文件。
--   3. 执行后建议补一次数据检查：
--      SELECT COUNT(*) FROM books WHERE archived = 1;  -- 初始应为 0
