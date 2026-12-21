CREATE DATABASE IF NOT EXISTS library_mvp
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;
USE library_mvp;

CREATE TABLE IF NOT EXISTS books (
    id INT PRIMARY KEY,
    title VARCHAR(200) NOT NULL,
    author VARCHAR(100),
    category VARCHAR(100),
    total INT NOT NULL,
    available INT NOT NULL,
    publisher VARCHAR(200),
    isbn VARCHAR(40),
    published_at DATE NULL,
    page_count INT NOT NULL DEFAULT 0,
    description TEXT,
    cover_path VARCHAR(1000),
    location VARCHAR(200),
    tags TEXT,
    archived TINYINT NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS kinds (
    id INT PRIMARY KEY,
    code VARCHAR(40) NOT NULL UNIQUE,
    name VARCHAR(100) NOT NULL UNIQUE,
    description VARCHAR(500) NOT NULL DEFAULT '',
    enabled TINYINT NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS readers (
    id INT PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    type VARCHAR(50),
    phone VARCHAR(40)
);

CREATE TABLE IF NOT EXISTS loans (
    id INT AUTO_INCREMENT PRIMARY KEY,
    reader_id INT NOT NULL,
    book_id INT NOT NULL,
    borrow_date DATE NOT NULL,
    due_date DATE NOT NULL,
    return_date DATE NULL,
    returned TINYINT NOT NULL DEFAULT 0,
    renew_count INT NOT NULL DEFAULT 0,
    CONSTRAINT fk_loans_reader FOREIGN KEY (reader_id) REFERENCES readers(id),
    CONSTRAINT fk_loans_book FOREIGN KEY (book_id) REFERENCES books(id),
    INDEX idx_loans_reader(reader_id),
    INDEX idx_loans_book(book_id)
);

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

CREATE TABLE IF NOT EXISTS users (
    id INT PRIMARY KEY,
    username VARCHAR(100) NOT NULL UNIQUE,
    password_salt VARBINARY(32) NOT NULL,
    password_hash VARBINARY(32) NOT NULL,
    enabled TINYINT NOT NULL DEFAULT 1,
    blacklisted TINYINT NOT NULL DEFAULT 0,
    last_login DATETIME NULL
);

CREATE TABLE IF NOT EXISTS users_profile (
    id INT PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    phone VARCHAR(40),
    FOREIGN KEY (id) REFERENCES users(id)
);

CREATE TABLE IF NOT EXISTS workers (
    user_id INT PRIMARY KEY,
    employee_no VARCHAR(40) NOT NULL UNIQUE,
    FOREIGN KEY (user_id) REFERENCES users(id)
);

CREATE TABLE IF NOT EXISTS roles (
    role_code VARCHAR(40) PRIMARY KEY,
    role_name VARCHAR(80) NOT NULL
);

CREATE TABLE IF NOT EXISTS permissions (
    permission_code VARCHAR(60) PRIMARY KEY,
    permission_name VARCHAR(100) NOT NULL
);

CREATE TABLE IF NOT EXISTS user_roles (
    user_id INT NOT NULL,
    role_code VARCHAR(40) NOT NULL,
    PRIMARY KEY (user_id, role_code),
    FOREIGN KEY (user_id) REFERENCES users(id),
    FOREIGN KEY (role_code) REFERENCES roles(role_code)
);

CREATE TABLE IF NOT EXISTS role_permissions (
    role_code VARCHAR(40) NOT NULL,
    permission_code VARCHAR(60) NOT NULL,
    PRIMARY KEY (role_code, permission_code),
    FOREIGN KEY (role_code) REFERENCES roles(role_code),
    FOREIGN KEY (permission_code) REFERENCES permissions(permission_code)
);

CREATE TABLE IF NOT EXISTS system_settings (
    id INT PRIMARY KEY,
    library_name VARCHAR(200) NOT NULL,
    opening_time VARCHAR(5) NOT NULL,
    closing_time VARCHAR(5) NOT NULL,
    loan_days INT NOT NULL DEFAULT 30,
    max_renewals INT NOT NULL DEFAULT 1,
    overdue_fine_cents_per_day INT NOT NULL DEFAULT 0,
    updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS notices (
    id INT AUTO_INCREMENT PRIMARY KEY,
    title VARCHAR(200) NOT NULL,
    content TEXT,
    published TINYINT NOT NULL DEFAULT 1,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS audit_logs (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    operator VARCHAR(100),
    action VARCHAR(100) NOT NULL,
    detail VARCHAR(500),
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_audit_created(created_at)
);

CREATE TABLE IF NOT EXISTS data_revisions (
    domain VARCHAR(32) PRIMARY KEY,
    revision BIGINT NOT NULL DEFAULT 0
);

INSERT IGNORE INTO data_revisions(domain, revision) VALUES
    ('core', 0),
    ('settings', 0),
    ('notices', 0),
    ('audit', 0);

INSERT IGNORE INTO system_settings
    (id, library_name, opening_time, closing_time, loan_days, max_renewals, overdue_fine_cents_per_day)
VALUES
    (1, 'Books Management System', '08:00', '22:00', 30, 1, 0);

-- 演示公告
INSERT INTO notices (title, content)
SELECT '开馆通知', '图书馆正常开放，请按需借阅。'
WHERE NOT EXISTS (SELECT 1 FROM notices);

INSERT IGNORE INTO roles(role_code, role_name) VALUES
    ('reader', '读者'),
    ('librarian', '馆员'),
    ('administrator', '管理员'),
    ('statistician', '统计员');

INSERT IGNORE INTO permissions(permission_code, permission_name) VALUES
    ('borrow', '借阅图书'),
    ('manage_books', '管理图书'),
    ('manage_readers', '管理读者'),
    ('manage_workers', '管理馆员'),
    ('view_statistics', '查看统计');

INSERT IGNORE INTO role_permissions(role_code, permission_code) VALUES
    ('reader', 'borrow'),
    ('librarian', 'borrow'),
    ('librarian', 'manage_books'),
    ('librarian', 'manage_readers'),
    ('administrator', 'borrow'),
    ('administrator', 'manage_books'),
    ('administrator', 'manage_readers'),
    ('administrator', 'manage_workers'),
    ('administrator', 'view_statistics'),
    ('statistician', 'view_statistics');

INSERT IGNORE INTO books
    (id, title, author, category, total, available, publisher)
VALUES
    (1001, '软件工程导论', '张海藩', '计算机', 10, 8, ''),
    (1002, 'C++ Primer', 'Stanley Lippman', '计算机', 6, 4, ''),
    (1003, '百年孤独', '加西亚·马尔克斯', '文学', 5, 5, '');

INSERT IGNORE INTO readers(id, name, type, phone) VALUES
    (1, '张三', '本科生', '13800000001'),
    (2, '李四', '研究生', '13800000002'),
    (3, '王老师', '教师', '13800000003');

INSERT IGNORE INTO loans
    (id, reader_id, book_id, borrow_date, due_date, returned)
VALUES
    (1, 1, 1001, DATE_SUB(CURRENT_DATE, INTERVAL 5 DAY),
     DATE_ADD(CURRENT_DATE, INTERVAL 25 DAY), 0),
    (2, 2, 1002, DATE_SUB(CURRENT_DATE, INTERVAL 40 DAY),
     DATE_SUB(CURRENT_DATE, INTERVAL 10 DAY), 0);

-- Demo account credentials are stored in the database, not seeded by the application.
-- Change these passwords immediately after importing the sample data.
-- The salt/hash pairs use the application's PBKDF2-HMAC-SHA256 (120000 iteration) format.
INSERT IGNORE INTO users
    (id, username, password_salt, password_hash, enabled, blacklisted)
VALUES
    (2, 'reader', UNHEX('ffeeddccbbaa99887766554433221100'),
     UNHEX('7082112d007a8a9cdf026b2e7e0235b28d7e3004056ce07570cfbc935991ac44'), 1, 0),
    (10000, 'admin', UNHEX('00112233445566778899aabbccddeeff'),
     UNHEX('bf26bc824cdbc3f49c06a28a400a3425f249c4caa77804920b5fe349a7fa55fc'), 1, 0);

INSERT IGNORE INTO users_profile(id, name, phone) VALUES
    (2, '李四', '13800000002'),
    (10000, '系统管理员', '');

INSERT IGNORE INTO workers(user_id, employee_no) VALUES
    (10000, 'ADMIN-001');

INSERT IGNORE INTO user_roles(user_id, role_code) VALUES
    (2, 'reader'),
    (10000, 'administrator');

-- Create a dedicated runtime account with a unique password chosen by the operator.
-- Run these statements as a MySQL administrator after replacing CHANGE_ME:
-- CREATE USER 'library_app'@'127.0.0.1' IDENTIFIED BY 'CHANGE_ME';
-- GRANT SELECT, INSERT, UPDATE, DELETE, CREATE, ALTER, INDEX, REFERENCES
--     ON library_mvp.* TO 'library_app'@'127.0.0.1';
-- FLUSH PRIVILEGES;
