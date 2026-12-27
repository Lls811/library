# 图书管理系统网络版

适用于一个馆、一个服务端进程、多个 Qt 桌面客户端。原有桌面程序默认使用本地数据库配置。网络版使用相同的 MySQL 表，客户端只需要服务器地址和个人账号。

## 1. 选用程序

| 程序 | 用法 |
|---|---|
| LibraryServer.exe | 在数据库所在电脑或内网应用服务器上启动。默认监听 127.0.0.1:8080，使用 `--host` 指定内网 IPv4 地址 |
| LibraryClient.exe | 读者、馆员和管理员使用的网络客户端。无需安装 MySQL 或配置数据库密码 |
| Books Management System.exe | 开发和兼容入口。默认直连数据库，传入 `--mode remote` 可切到网络模式 |

本机联调时，两端可以省略启动参数。服务端仍需数据库凭据，客户端首次运行需确认地址。

| 配置 | 默认值或读取顺序 |
|---|---|
| 服务端监听 | `--host 127.0.0.1 --port 8080`，仅本机可访问 |
| 服务端数据库 | 主机 `127.0.0.1`、端口 `3306`、库名 `library_mvp`。用户名和密码必填 |
| 客户端地址 | `--server` 优先，其次 `LIBRARY_SERVER_URL`。都未提供时弹窗，预填上次确认的地址，首次为 `http://127.0.0.1:8080` |

局域网访问路径为 **Qt 客户端 → HTTP → LibraryServer → MySQL**。无需域名、证书或反向代理。HTTP 会明文传输账号密码、会话令牌和业务数据，请仅在可信内网使用，不要将服务暴露到公网。

## 2. 启动服务端

1. 准备 MySQL 8，使用已有的图书管理系统数据库前先备份。仅全新演示库需要导入仓库的 `sql/library_mvp.sql`。已有库不要重复导入示例数据。启动时服务端会执行现有的结构迁移逻辑，需要相应数据库权限。
2. 在服务端的 PowerShell 中设置以下进程环境变量。替换用户名、数据库名和路径。示例中的密码由交互框读取，输入的是 **MySQL 账号密码**。使用打包程序时，在解压后的 LibraryServer 目录执行。

```powershell
$env:LIBRARY_DB_HOST = "127.0.0.1"
$env:LIBRARY_DB_PORT = "3306"
$env:LIBRARY_DB_NAME = "library_mvp"
$env:LIBRARY_DB_USER = "library_app"
$credential = Get-Credential -UserName $env:LIBRARY_DB_USER -Message "MySQL"
$env:LIBRARY_DB_PASSWORD = $credential.GetNetworkCredential().Password
try {
    # 请替换为服务端电脑的实际内网 IPv4 地址。仅在本机使用时填 127.0.0.1。
    .\LibraryServer.exe --host 192.168.1.100 --port 8080
} finally {
    Remove-Item Env:LIBRARY_DB_PASSWORD
}
```

3. 保持进程运行。在另一个终端执行健康检查，返回 `ok = True`、`data = ready` 表示可连接数据库。

```powershell
Invoke-RestMethod http://192.168.1.100:8080/api/v1/health
```

服务端仅读取进程环境变量，不读取原桌面客户端的 database.ini。若提示缺少 QMYSQL，检查 sqldrivers/qsqlmysql.dll、libmysql.dll、OpenSSL 和 Microsoft Visual C++ x64 运行库。数据库只需允许应用服务器连接。完成切换后收回旧客户端直连数据库的权限并轮换旧凭据。

## 3. 启动客户端

解压整个客户端目录，运行 LibraryClient.exe，输入服务器根地址。也可通过命令行或环境变量 `LIBRARY_SERVER_URL` 指定，命令行优先。地址不含 /api/v1。

```powershell
.\LibraryClient.exe --server http://192.168.1.100:8080
```

登录使用图书系统个人账号。首次安装的超级管理员必须及时修改默认密码。对其他电脑开放服务前，处理演示账号、默认密码和不再使用的账号。令牌仅保存在进程内，注销、密码修改、账号停用或服务端重启后需要重新登录。

## 4. 检查局域网连接

1. 在服务端电脑运行 `ipconfig`，确认与客户端同一内网的网卡地址。上面的服务端、健康检查和客户端示例应使用同一个地址和端口。`LIBRARY_DB_HOST` 单独指定 MySQL 所在主机。
2. 在客户端电脑执行第 2 节的健康检查。若连接失败，检查监听地址和防火墙是否允许受信任的客户端访问服务端 TCP 8080 端口。无需向客户端开放 MySQL 端口。
3. 如果客户端曾保存 HTTPS 地址，请将连接框中的地址改为 `http://服务器内网地址:8080`。显式填写的 HTTPS 地址仍按原协议访问，不会在证书校验失败时自动重试 HTTP。
4. 省略 `--host` 时只能使用本机地址 `http://127.0.0.1:8080`。需要同时监听所有 IPv4 网卡时可指定 `--host 0.0.0.0`，并用防火墙限制来源。客户端始终填写实际服务器地址。

## 5. 通信和权限

所有路径使用 /api/v1 前缀。请求体和响应使用 UTF-8 JSON。登录成功后携带 `Authorization: Bearer <token>`。服务端从会话恢复身份，按请求检查账号状态、角色和凭据是否变化。会话有效期两小时。失败登录按账号和直连来源限流。

| 用途 | 路径示例 |
|---|---|
| 登录、身份、注销、修改本人密码 | POST /auth/login、GET /auth/me、POST /auth/logout、PUT /auth/password |
| 目录、详情、封面 | GET /books?page=1&pageSize=20、GET /books/1003、GET /books/1003/cover |
| 图书维护 | POST /books、PUT 或 DELETE /books/1003、POST /books/archive、POST /books/restore |
| 查询、借阅、归还、续借 | GET /loans、POST /loans/borrow、POST /loans/return、POST /loans/renew |
| 预约、取消 | GET、POST、DELETE /reservations |
| 其他业务 | /categories、/readers、/workers、/statistics、/settings、/notices、/audit、/dashboard、/notifications |
| 跨客户端同步 | GET /revisions |

登录请求字段为 username 和 password。读者借书只需 bookId，馆员代办另传 readerId。编辑图书先读取详情并保留 version，过期提交返回 409。服务器不会返回密码哈希和盐，也不接受客户端提交的审计事件。请求体上限为 8 MiB。图书封面以 Base64 传输，目录接口省略原图数据，客户端根据可见区域异步获取并缓存。

网络层把结果映射到现有 OperationResult 和 QueryResult。401 表示身份无效，403 表示没有权限，409 表示业务冲突。登录、目录、封面和版本轮询异步执行。部分旧页面保留同步返回接口，有限时等待，期间会暂停用户输入。超时后先刷新核实写入结果。相同会话使用相同 Idempotency-Key 重发相同业务写入时，服务端在十分钟内返回已成功的结果。手工再次点击会生成新的编号。会话和去重记录保存在单进程内，重启后失效。

版本默认每两秒检查一次，断网时逐步延长至三十秒。每个 HTTP 工作线程持有独立的 Qt SQL 连接，服务端允许并发读取，写入和登录按顺序执行。日志在业务成功后追加，日志写入失败会报告给服务端，未与业务事务原子绑定。当前适合小规模受控内网，尚未验证公网、多实例、高负载和跨机容灾。

## 6. 从源码构建和测试

在 Qt 6 MinGW 开发终端中进入仓库根目录。确保 cmake、ninja、g++、Qt bin 目录位于 PATH，CMake 可找到 Qt 6 的 Core、Network、Sql、Widgets、LinguistTools 和 Test 模块。cpp-httplib 0.26.0 已随仓库提供，许可见 third_party/httplib/LICENSE。

```powershell
cmake -S . -B build/network -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/network --parallel 4
ctest --test-dir build/network --output-on-failure
python tests/network/integration.py build/network
.\scripts\package_network.ps1
```

集成测试需要 Python 3.9+、mysqld、mysql、mysqladmin 和 Qt QMYSQL 驱动。脚本在构建目录创建临时 MySQL 实例、随机端口和测试账号，运行服务端、Qt 离屏窗口和第二个客户端，再关闭测试进程并清理临时库。它不会连接个人配置中的数据库。默认 CTest 不连接 MySQL。

打包脚本从 Qt bin 目录复制 MySQL 8 和 OpenSSL 3 运行库，也可通过 -MysqlBin 指定对应目录。输出为 build/packages/LibraryClient.zip 和 LibraryServer.zip。请使用干净的打包目录，避免混入个人文件。


## 7. 在 Qt Creator 中联调

1. 打开仓库根目录的 [CMakeLists.txt](../CMakeLists.txt)，选择安装完整 Qt 组件的 Desktop Kit，例如 Qt 6.12.0 MinGW 64-bit。选择 Debug 或 Release，运行 CMake，先构建 `LibraryServer` 和 `LibraryClient`。
2. 在「项目 → 运行」中切换可执行目标，按下表配置。两端使用同一套 Kit 和构建配置，示例在本机运行。

| 运行目标 | 命令行参数 | 运行环境 |
|---|---|---|
| `LibraryServer` | `--host 127.0.0.1 --port 8080` | 第 2 节的 `LIBRARY_DB_*` 环境变量。确认所选 Kit 有匹配的 QMYSQL 驱动和运行库 |
| `LibraryClient` | `--server http://127.0.0.1:8080` | 只需服务地址，无需数据库凭据 |
| `BooksManagementSystem` | 留空进入单机版，传入与 Client 相同的参数可联调网络版 | 单机版使用本地连接向导 |

3. 先运行 `LibraryServer`。在 PowerShell 中执行 `Invoke-RestMethod http://127.0.0.1:8080/api/v1/health`，确认 `data` 为 `ready`。保持服务进程运行，切换运行目标为 `LibraryClient`，启动后登录。
4. 如果启动客户端时自动构建导致服务端退出，检查 Qt Creator 的「构建和运行 → 常规 → 构建前停止应用程序」设置，也可以从终端单独运行服务端。若已有服务占用 8080，可复用已确认的实例，或将两端参数和健康检查端口一起改成 8081。

数据库密码只提供给服务端。避免把真实密码写入项目文件、共享运行配置或截图。如需避免在 IDE 中保存密码，可用第 2 节的 PowerShell 命令启动构建目录里的服务端，在 Qt Creator 中调试客户端。
