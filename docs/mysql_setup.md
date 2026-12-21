# MySQL 初始化与连接

## 1. 初始化数据库

先安装并启动 MySQL Server。应用通过 Qt `QMYSQL` 驱动和 MySQL/MariaDB 客户端库连接，不需要 MySQL ODBC。然后使用 MySQL Workbench 打开并执行 [`sql/library_mvp.sql`](../sql/library_mvp.sql)，或在命令提示符导入：

```bat
mysql -u root -p < sql\library_mvp.sql
```

该脚本创建 `library_mvp` 数据库和应用所需表，并将原先写在程序启动代码中的示例图书、读者、借阅记录和账号数据写入数据库。使用 `INSERT IGNORE`，不会覆盖相同主键的现有数据。脚本末尾包含创建专用应用账号的注释示例；请先替换为唯一强密码，再按部署环境配置账号 host 和权限。应用账号需要对该数据库执行 CRUD，以及首次运行/迁移所需的 `CREATE`、`ALTER` 和 `INDEX` 权限。

初始示例登录账号存储在数据库：

- 管理员：`admin` / `admin`
- 读者：`reader` / `123456`

这些仅用于本地演示，首次登录后请立即修改。数据库账号与应用登录账号是两套不同凭证。

## 2. 配置应用连接

应用不再使用源码里的 root 密码，也不自动创建数据库。运行前在 PowerShell 配置连接环境变量；数据库用户名和密码为必填：

```powershell
$env:LIBRARY_DB_HOST = "127.0.0.1"
$env:LIBRARY_DB_PORT = "3306"
$env:LIBRARY_DB_NAME = "library_mvp"
$env:LIBRARY_DB_USER = "library_app"
$env:LIBRARY_DB_PASSWORD = Read-Host "MySQL application password"
.\scripts\run_library.ps1
```

本机连接变量已配置为 Windows 用户级变量，`scripts/run_library.ps1` 会在启动应用时从用户环境读取并传入进程，不会显示或写入密码。非本机数据库请修改 host、port 和授权账号 host。不要将数据库密码写入源码或提交到版本控制。Qt MySQL 插件及其客户端 DLL 必须可由 Qt 加载；本项目的 MSYS2/MinGW Qt 环境使用 `qsqlmysql.dll` 和 `libmariadb.dll`。

应用启动时由 `MySqlConnection` 连接指定数据库，`MigrationManager` 确保核心表、权限表以及系统设置、公告和操作日志表存在，并迁移缺少的图书详情列、下架状态列和分类表。旧库中尚未登记的图书分类会自动导入分类表，借阅和预约表会补齐读者/图书外键；若旧库含有指向不存在读者或图书的记录，迁移会失败并显示数据库错误，请先备份并修复孤立记录。日常借还、预约、图书/分类修改和账号资料修改各自在相关数据库事务中提交；业务校验与对应 SQL 写入原子执行，失败时不更新界面工作列表。系统设置、公告和操作日志分别独立保存。原本保存在本机 `QSettings` 的 Team 4 数据会在首次启动时迁入 MySQL，之后 MySQL 是这些数据的运行时数据源。连接或加载失败时会在状态栏显示错误，登录也会被阻止；不会回退到内存演示数据。空库不会自动生成管理员账号，需要先导入初始化 SQL。

本机 MySQL 以用户进程运行，不是 Windows 服务。电脑重启后如服务器未运行，可在 PowerShell 启动：

```powershell
$base = Join-Path $env:ProgramFiles "MySQL\MySQL Server 8.4"
$data = Join-Path $env:LOCALAPPDATA "MySQL\library-feature-statistics\data"
Start-Process -FilePath (Join-Path $base "bin\mysqld.exe") `
  -ArgumentList "--basedir=$base", "--datadir=$data", "--port=3306", `
    "--bind-address=127.0.0.1", "--mysqlx=0"
```

## 3. 多客户端刷新与并发保护

应用通过 `data_revisions` 表记录核心业务数据、系统设置、公告和操作日志的版本。各客户端每 2 秒检查一次版本；发现变化后重新读取对应数据，并刷新相关页面。日常业务写入会锁定核心版本行，并在同一个短事务中完成相应记录校验、写入和版本递增；编辑或删除已有图书、分类、读者和馆员账号时，还会比对操作开始时读取的记录，发现同一记录已被其他客户端修改就拒绝提交。

常规借还和资料修改已不再提交整份内存快照。旧的 `saveAll()` 仅保留给初始化/迁移及兼容验证，不用于页面的日常写入。请确保所有客户端升级到包含事务写入和版本检查的应用版本。直接 SQL 修改和未升级客户端不会递增版本记录，不能触发刷新或获得应用层并发保护。

## 4. 环境限制

本地开发配置使用 MySQL Server 8.4、`127.0.0.1:3306/library_mvp` 与专用 `library_app` 账号；连接信息保存在当前 Windows 用户环境变量中，数据库文件位于用户本地 AppData，不属于仓库内容。重新打开的终端或 IDE 若尚未接收到新环境变量，请重新登录 Windows 或在当前 PowerShell 按第 2 节重新设置后再启动应用。

可选择启用真实数据库集成测试（连接当前配置的 MySQL 数据库，验证样例读取与账号哈希、事务回滚、各数据域版本递增，以及两个独立客户端连接下的过期写入冲突）：

```powershell
cmake -S . -B build -DLIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

在其他部署环境若缺少 MySQL Server，请先安装并启动服务器；若 Qt 启动报 `QMYSQL 驱动不可用`，请检查 Qt `sqldrivers` 目录、`libmariadb.dll` 的搜索路径和当前应用使用的 Qt 安装。
