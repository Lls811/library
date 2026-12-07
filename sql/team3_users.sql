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
