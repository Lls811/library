-- 队员 4：统计与系统信息模块建表脚本（MySQL 8.0）
-- 说明：与 src/librarydatabase.cpp 中现有建表语句保持同一套库（library_mvp）。

CREATE TABLE IF NOT EXISTS system_settings (
    id INT PRIMARY KEY,
    library_name VARCHAR(200) NOT NULL,
    opening_time VARCHAR(5) NOT NULL,
    closing_time VARCHAR(5) NOT NULL,
    loan_days INT NOT NULL DEFAULT 30,
    max_renewals INT NOT NULL DEFAULT 1,
    overdue_fine_cents_per_day INT NOT NULL DEFAULT 0,
    updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO system_settings
    (id, library_name, opening_time, closing_time, loan_days, max_renewals, overdue_fine_cents_per_day)
VALUES
    (1, 'Books Management System', '08:00', '22:00', 30, 1, 0)
ON DUPLICATE KEY UPDATE id = id;

CREATE TABLE IF NOT EXISTS notices (
    id INT AUTO_INCREMENT PRIMARY KEY,
    title VARCHAR(200) NOT NULL,
    content TEXT,
    published TINYINT NOT NULL DEFAULT 1,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS audit_logs (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    operator VARCHAR(100),
    action VARCHAR(100) NOT NULL,
    detail VARCHAR(500),
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_audit_created (created_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS data_revisions (
    domain VARCHAR(32) PRIMARY KEY,
    revision BIGINT NOT NULL DEFAULT 0
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT IGNORE INTO data_revisions(domain, revision) VALUES
    ('core', 0),
    ('settings', 0),
    ('notices', 0),
    ('audit', 0);

-- 演示公告
INSERT INTO notices (title, content)
SELECT '开馆通知', '图书馆正常开放，请读者按需借阅。'
WHERE NOT EXISTS (SELECT 1 FROM notices);
