-- 队员 2：借阅业务的建表与升级脚本。
-- 可以在已有 library_mvp 库上重复执行：建表用 IF NOT EXISTS，加列前先查 information_schema。
USE library_mvp;

-- 预约表：读者对“已借空”的图书排队，归还时按预约先后晋升为待取书。
-- state: 0 排队中 / 1 待取书 / 2 已借出 / 3 已取消
CREATE TABLE IF NOT EXISTS reservations (
    id INT PRIMARY KEY,
    reader_id INT NOT NULL,
    book_id INT NOT NULL,
    created_date DATE NOT NULL,
    state TINYINT NOT NULL DEFAULT 0,
    ready_date DATE NULL,
    INDEX idx_reservations_book(book_id),
    INDEX idx_reservations_reader(reader_id),
    CONSTRAINT fk_reservations_reader FOREIGN KEY (reader_id) REFERENCES readers(id),
    CONSTRAINT fk_reservations_book FOREIGN KEY (book_id) REFERENCES books(id)
);

-- 借阅记录增加“已续借次数”。
-- MySQL 8 不支持 ADD COLUMN IF NOT EXISTS，所以先查 information_schema 再决定是否 ALTER，
-- 这样脚本重复执行也不会报 “Duplicate column name”。
SET @renew_count_exists := (
    SELECT COUNT(*) FROM information_schema.COLUMNS
    WHERE TABLE_SCHEMA = DATABASE()
      AND TABLE_NAME = 'loans'
      AND COLUMN_NAME = 'renew_count'
);
SET @migrate_renew_count := IF(
    @renew_count_exists = 0,
    'ALTER TABLE loans ADD COLUMN renew_count INT NOT NULL DEFAULT 0',
    'DO 0'
);
PREPARE migrate_loans FROM @migrate_renew_count;
EXECUTE migrate_loans;
DEALLOCATE PREPARE migrate_loans;

-- 在旧数据库中补齐读者/图书外键。存在孤立记录时 ALTER 会失败，应先修复数据。
SET @fk_exists := (
    SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS
    WHERE CONSTRAINT_SCHEMA = DATABASE()
      AND TABLE_NAME = 'loans'
      AND CONSTRAINT_NAME = 'fk_loans_reader'
);
SET @migrate_fk := IF(
    @fk_exists = 0,
    'ALTER TABLE loans ADD CONSTRAINT fk_loans_reader FOREIGN KEY (reader_id) REFERENCES readers(id)',
    'DO 0'
);
PREPARE migrate_fk FROM @migrate_fk;
EXECUTE migrate_fk;
DEALLOCATE PREPARE migrate_fk;

SET @fk_exists := (
    SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS
    WHERE CONSTRAINT_SCHEMA = DATABASE()
      AND TABLE_NAME = 'loans'
      AND CONSTRAINT_NAME = 'fk_loans_book'
);
SET @migrate_fk := IF(
    @fk_exists = 0,
    'ALTER TABLE loans ADD CONSTRAINT fk_loans_book FOREIGN KEY (book_id) REFERENCES books(id)',
    'DO 0'
);
PREPARE migrate_fk FROM @migrate_fk;
EXECUTE migrate_fk;
DEALLOCATE PREPARE migrate_fk;

SET @fk_exists := (
    SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS
    WHERE CONSTRAINT_SCHEMA = DATABASE()
      AND TABLE_NAME = 'reservations'
      AND CONSTRAINT_NAME = 'fk_reservations_reader'
);
SET @migrate_fk := IF(
    @fk_exists = 0,
    'ALTER TABLE reservations ADD CONSTRAINT fk_reservations_reader FOREIGN KEY (reader_id) REFERENCES readers(id)',
    'DO 0'
);
PREPARE migrate_fk FROM @migrate_fk;
EXECUTE migrate_fk;
DEALLOCATE PREPARE migrate_fk;

SET @fk_exists := (
    SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS
    WHERE CONSTRAINT_SCHEMA = DATABASE()
      AND TABLE_NAME = 'reservations'
      AND CONSTRAINT_NAME = 'fk_reservations_book'
);
SET @migrate_fk := IF(
    @fk_exists = 0,
    'ALTER TABLE reservations ADD CONSTRAINT fk_reservations_book FOREIGN KEY (book_id) REFERENCES books(id)',
    'DO 0'
);
PREPARE migrate_fk FROM @migrate_fk;
EXECUTE migrate_fk;
DEALLOCATE PREPARE migrate_fk;

-- 说明：
-- 1. 应用启动时 LibraryDatabase::createSchema() 也会做同样的补表补列，
--    因此“先跑 library_mvp.sql，再启动程序”同样能得到正确结构。
-- 2. 预约只对“可借数量为 0”的图书开放，所以样例数据里不预置预约记录，
--    避免与借阅库存状态不一致；需要演示时先在界面把某本书借空再预约。
