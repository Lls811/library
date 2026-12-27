# 数据库与持久化说明

本文说明 MySQL 初始化、连接配置、表职责、迁移、事务并发和多客户端同步。架构层次见 [architecture.md](./architecture.md)，业务规则见 [modules.md](./modules.md)。

## 1. 环境与初始化

系统使用 Qt `QMYSQL` 驱动连接 MySQL/MariaDB（不需要 ODBC），默认数据库名为 `library_mvp`。先准备 MySQL Server，再执行初始化脚本：

```powershell
mysql -u root -p < sql\library_mvp.sql
```

[`sql/library_mvp.sql`](../sql/library_mvp.sql) 会创建数据库、业务表、权限目录和演示数据；只注入实际拥有登录账号的人员（读者 `id=2`、初始超级管理员 `id=10000`）。脚本包含 `INSERT IGNORE`，不会覆盖相同主键的已有数据；脚本末尾保留了创建专用应用账号的注释示例，请替换为唯一强密码后执行。应用账号至少需要目标数据库的 CRUD，以及首次迁移所需的 `CREATE`、`ALTER`、`INDEX` 权限。

初始化演示账号仅用于本地开发：

- 初始超级管理员：`admin` / `admin`（`workers.is_super_admin=1`，角色类别为管理员）
- 读者：`reader` / `123456`

数据库账号与应用登录账号是两套凭证；首次使用后应立即修改演示账号密码。

## 2. 应用连接配置

**首次运行向导**：直接启动 `Books Management System.exe`（或 `.\scripts\run_library.ps1`），首次启动会弹出「首次连接数据库」向导，填写主机、端口、数据库名、用户名和密码；点击「测试连接」验证通过后保存。此后每次启动自动读取该配置，**无需设置临时环境变量，也无需运行脚本传参**。

配置保存在当前用户配置目录，不写入源码或 Git：

```
%APPDATA%\BooksManagementSystem\Books Management System\database.ini
```

- 密码在 Windows 上通过当前用户上下文的 DPAPI（`CryptProtectData`）加密后以 Base64 存盘，明文不会出现在配置文件中；其他平台降级为轻量混淆。加密结果与当前 Windows 用户绑定，换用户或换机器后需重新输入密码。
- 实现位于 `src/infrastructure/config/ConnectionSettings.{h,cpp}` 与 `src/presentation/dialogs/databasesetupdialog.{h,cpp}`；`MySqlConnection::open()` 优先读取已保存配置，`MySqlConnection::testConnection()` 供向导做连接探测。
- 已保存配置失效时（MySQL 未启动、密码变更等），启动阶段会自动弹出预填旧值的向导供修正；登录后管理员也可从右上角个人菜单「数据库连接设置…」修改，保存后重启应用完全生效。
- 「测试连接」不通过时不会保存配置，可直接在向导内重试。删除上述 `database.ini` 即可恢复首次运行状态，或调用 `ConnectionSettings::clear()`。

兼容旧部署方式：若没有保存配置，仍可回退读取 `LIBRARY_DB_HOST/PORT/NAME/USER/PASSWORD` 环境变量（集成测试 `mysql_connection_test` 走这条路径）；显式设置 `LIBRARY_DB_SOURCE=env` 可强制环境变量优先于已保存配置。

`scripts/run_library.ps1` 现在只负责定位并启动可执行文件，可用 `-Executable <path>` 指定路径。不要把真实密码写入源码、脚本或 Git。缺少 `QMYSQL` 插件时，检查 Qt 的 `sqldrivers` 目录以及 `libmariadb.dll` 搜索路径。

应用不会自动创建数据库，也不会回退到内置演示账号；空库必须先执行初始化 SQL。连接或迁移失败时会显示明确错误并阻止登录。

本机曾以用户进程方式运行 MySQL 8.4；重启电脑后如服务未运行，可用以下方式启动（路径按实际安装调整）：

```powershell
$base = Join-Path $env:ProgramFiles "MySQL\MySQL Server 8.4"
$data = Join-Path $env:LOCALAPPDATA "MySQL\library-feature-statistics\data"
Start-Process -FilePath (Join-Path $base "bin\mysqld.exe") `
  -ArgumentList "--basedir=$base", "--datadir=$data", "--port=3306", `
    "--bind-address=127.0.0.1", "--mysqlx=0"
```

## 3. 数据模型

### 3.1 表职责

| 数据域 | 表 | 主要职责 |
|---|---|---|
| 图书目录 | `books`、`kinds` | 图书元数据、总册数/可借册数、ISBN、出版社、详情、封面、位置、标签、下架状态；分类编码、名称、说明、启用状态。封面图片本体存于 `books.cover_data`（`MEDIUMBLOB`），`cover_path` 仅保留来源文件名/兼容旧库路径 |
| 账号与资料 | `users`、`users_profile`、`readers`、`workers` | 登录名、密码盐/哈希、启用/黑名单、最后登录；读者资料与馆员工号/角色信息；`workers.is_super_admin` 标记初始超级管理员 |
| 角色权限 | `roles`、`permissions`、`user_roles`、`role_permissions` | 角色目录、权限目录及关联；当前角色为读者、馆员、管理员（含初始超级管理员） |
| 借阅与预约 | `loans`、`reservations` | 借阅/应还/归还日期、归还状态、续借次数；预约状态和到书日期 |
| 系统运营 | `system_settings`、`notices`、`audit_logs` | 开放时间、借阅规则、公告内容/发布状态、操作日志（应用层保留最近 500 条） |
| 客户端同步 | `data_revisions` | 记录 `core`、`settings`、`notices`、`audit` 四个数据域的版本号 |

### 3.2 关系图

```mermaid
erDiagram
    USERS ||--o| USERS_PROFILE : "profile"
    USERS ||--o{ USER_ROLES : "assigned"
    ROLES ||--o{ USER_ROLES : "contains"
    ROLES ||--o{ ROLE_PERMISSIONS : "grants"
    PERMISSIONS ||--o{ ROLE_PERMISSIONS : "granted"
    USERS ||--o| WORKERS : "staff"
    USERS |o--o| READERS : "same id for reader"
    READERS ||--o{ LOANS : "borrows"
    BOOKS ||--o{ LOANS : "loaned"
    READERS ||--o{ RESERVATIONS : "reserves"
    BOOKS ||--o{ RESERVATIONS : "reserved"
    KINDS ||--o{ BOOKS : "category name logical"
```

说明：

- `users_profile`、`workers` 通过用户 ID 关联 `users`；读者账号与 `readers` 业务记录使用相同 ID 对应。
- `loans` 与 `reservations` 对 `readers`、`books` 有外键，防止引用不存在的读者/图书。
- `books.category` 保存分类名称，`kinds.name` 管理分类；二者是逻辑关联，不是数据库外键。分类改名会在同一事务中同步更新图书分类字段。
- `system_settings`、`notices`、`audit_logs`、`data_revisions` 是独立运营/同步表，不参与图书借阅外键关系。
- 图书采用下架/恢复保护借阅历史，账号和分类采用停用而非物理删除，减少历史数据破坏。

## 4. 启动迁移

`ApplicationServices::initialize()` 在打开连接后调用 `MigrationManager::migrate()`（见 `src/infrastructure/mysql/MigrationManager.cpp`）。迁移可重复执行：

- `CREATE TABLE IF NOT EXISTS` 创建核心业务表、账号/角色权限表、系统设置/公告/日志表和 `data_revisions`；
- 为旧库补齐图书详情列、`archived`、`cover_data`、`loans.renew_count` 等字段；封面图片在图书管理页选择后压缩（≤800×1200、≤4 MB，优先 Qt 内置 PNG 编码）随图书记录写入本地数据库，目录/详情/工作台/详情抽屉统一读取该字节渲染；
- 检查并补齐借阅/预约外键；旧库中存在指向不存在读者或图书的孤立记录时迁移会失败并返回数据库错误，需要先备份和修复数据；
- 将旧库中尚未登记的非空图书分类导入 `kinds`，并初始化角色/权限目录与数据版本行；每次启动还会对账库存（以未归还借阅记录重算 `books.available`），有修正时递增 `core` 版本；
- 补齐 `workers.is_super_admin` 列；旧库统计员账号转为馆员并移除 `statistician` 角色及其权限映射；管理员权限收紧为人员/系统管理与统计查看，馆员保留图书/读者/借阅权限；
- 首次安装/旧库升级时确保存在初始超级管理员：已有管理员则提升其中一个（优先 `admin`）为 `is_super_admin=1`，否则自动创建 `admin/admin`（角色 `administrator`、超级管理员标记）并写入系统管理员资料。

初始化 SQL 与启动迁移职责不同：SQL 负责创建数据库和可直接登录的示例数据；`MigrationManager` 负责兼容旧库结构和首次安装的初始超级管理员保障。空数据库启动迁移后也会得到初始超级管理员账号，仍应在首次登录后修改默认密码。

## 5. 事务与并发

日常写入统一遵循“**应用服务校验并编排 → 仓储在事务中提交 → 应用服务返回结果**”：

- 图书/分类新增、编辑、删除、下架/恢复，借阅、归还、续借、预约/取消，读者/馆员资料与密码修改都在对应仓储事务中执行。
- 借阅事务会在锁保护下检查读者状态、图书库存/下架状态、重复借阅、待取预约归属等，再同时更新库存、借阅记录、预约状态和版本号；任何一步失败由 `DatabaseTransaction` 回滚。
- **库存唯一真相**：`books.available` 不再用 ±1 增量累计，而是每次借/还事务内按 `total − loans 中 returned=0 的条数` 重算（限制在 `[0,total]`）；`MySqlBookRepository::save` 编辑图书时也用真实未归还数计算，避免 `total−available` 反推把历史漂移固化。启动迁移另有一次可重入对账，纠正旧库漂移并递增 `core` 版本通知其他客户端。
- 核心业务写入会锁定 `data_revisions` 的 `core` 行，在同一事务中完成记录写入和版本递增；编辑/删除已有图书、分类、读者、馆员时还会比对读取时的原始记录，若被其他客户端修改则返回冲突。分类新增在该事务内复核主键/编码/名称唯一性（撞车时重新分配编号、重名返回中文 `Conflict`），`description` 的 null `QString` 统一转为空串以符合 `NOT NULL` 约束。
- 系统设置、公告、操作日志分别递增 `settings`、`notices`、`audit` 版本号，不与核心借阅行共用同一个版本锁。
- `MySqlLoanRepository` 的 `borrow/returnBook/renew/reserve/cancel` 在领域失败场景返回明确错误码（如 `NotFound`、`Conflict`、`Validation`、`Forbidden`、`Unavailable`、`Persistence`）。

核心版本行串行化适合当前规模；若并发写显著增加，可把版本锁细化到更小的数据域或使用行级版本列。

## 6. 多客户端刷新

- `src/main.cpp` 在初始化成功后创建 `DatabaseRevisionWatcher`，放入独立 `QThread` 运行；该线程使用自己的 `MySqlConnection` 每 2 秒读取一次 `data_revisions`。
- 发现版本变化时通过 `revisionsChanged(core, settings, notices, audit)` 信号通知 `MainWindow`：
  - `core`：重新查询图书、借阅、读者、馆员、统计并刷新对应页面；
  - `settings`：`SettingsApplicationService::reload()` 更新设置缓存，刷新借阅页与设置页；
  - `notices`：刷新公告页和右上角通知中心；
  - `audit`：刷新操作日志页。
- 直接执行 SQL 或旧版本客户端不会自动递增 `data_revisions`，因此无法触发应用内同步和并发保护。请确保所有客户端使用当前版本。
- 轮询线程错误通过 `errorOccurred` / `recovered` 信号显示在状态栏；`MainWindow` 不直接持有连接或线程对象。

## 7. 验证

默认关闭真实 MySQL 集成测试，普通构建运行 11 个使用内存仓储/Qt offscreen 的测试（含连接配置持久化测试）：

```powershell
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

需要验证当前配置的真实 MySQL 连接时启用：

```powershell
cmake -S . -B build -DLIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

`tests/database/connection_settings_test.cpp` 覆盖配置保存/读取/加密/覆盖/清除，不需要真实数据库；`tests/database/mysql_connection_test.cpp` 在 `initTestCase` 中把应用身份对齐桌面程序（QtTest 默认用 `qttest`，会读到另一个配置目录），因此能读取向导保存的同一份凭据，数据库不可用时才跳过。当前覆盖初始化、连接、`data_revisions` 读取、图书/读者仓储读取、管理员统计查询，以及事务内 `books.cover_data` 二进制 BLOB 写入 → 仓储/应用层读回后回滚（不留下数据）的往返验证；另有启动对账一致性、真实借/还后 `total − available == 未归还借阅数`、历史漂移自愈三个用例，借还用例用守卫对象清理现场。真实 MySQL 的完整事务冲突、回滚和迁移回归仍需在部署环境按发布检查表补充验证。
