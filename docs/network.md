# 图书管理系统网络版

适用于一个馆、一个服务端进程、多个 Qt 桌面客户端。原有桌面程序默认使用本地数据库配置。网络版使用相同的 MySQL 表，客户端只需要服务器地址和个人账号。

## 1. 选用程序

| 程序 | 用法 |
|---|---|
| LibraryServer.exe | 在数据库所在电脑或内网应用服务器上启动。只监听 127.0.0.1，默认端口 8080 |
| LibraryClient.exe | 读者、馆员和管理员使用的网络客户端。无需安装 MySQL 或配置数据库密码 |
| Books Management System.exe | 开发和兼容入口。默认直连数据库，传入 `--mode remote` 可切到网络模式 |

局域网访问路径为 **Qt 客户端 → HTTPS 反向代理 → 本机 LibraryServer → MySQL**。先在服务端电脑上完成本机联调，再配置跨电脑访问。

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
    .\LibraryServer.exe --port 8080
} finally {
    Remove-Item Env:LIBRARY_DB_PASSWORD
}
```

3. 保持进程运行。在另一个终端执行健康检查，返回 `ok = True`、`data = ready` 表示可连接数据库。

```powershell
Invoke-RestMethod http://127.0.0.1:8080/api/v1/health
```

服务端仅读取进程环境变量，不读取原桌面客户端的 database.ini。若提示缺少 QMYSQL，检查 sqldrivers/qsqlmysql.dll、libmysql.dll、OpenSSL 和 Microsoft Visual C++ x64 运行库。数据库只需允许应用服务器连接。完成切换后收回旧客户端直连数据库的权限并轮换旧凭据。

## 3. 启动客户端

解压整个客户端目录，运行 LibraryClient.exe，输入服务器根地址。也可通过命令行或环境变量 `LIBRARY_SERVER_URL` 指定，命令行优先。地址不含 /api/v1。

```powershell
.\LibraryClient.exe --server http://127.0.0.1:8080
```

登录使用图书系统个人账号。首次安装的超级管理员必须及时修改默认密码。对其他电脑开放服务前，处理演示账号、默认密码和不再使用的账号。令牌仅保存在进程内，注销、密码修改、账号停用或服务端重启后需要重新登录。

## 4. 其他电脑通过 HTTPS 访问

在服务端电脑上配置 HTTPS 反向代理。可用已有的 HTTPS 网关，或单独安装 Caddy 并参考随服务端提供的 Caddyfile.example。把示例域名换成其他电脑能解析到服务器的内网域名。若修改了服务端端口，同步修改反向代理的目标端口。

```powershell
caddy run --config .\Caddyfile.example --adapter caddyfile
```

示例使用 Caddy 内部证书颁发机构。将经过核实的根证书通过组织的证书管理流程分发到客户端信任库，私钥只留在服务器。也可使用机构签发的受信任证书。仅向授权网络开放 HTTPS 端口。客户端必须保留证书和主机名验证。生产部署还应在网关限制流量、请求大小和访问来源，并配置日志、数据库备份及恢复演练。安装包不包含 MySQL、Caddy 或证书。

```powershell
Invoke-RestMethod https://library.example.internal/api/v1/health
.\LibraryClient.exe --server https://library.example.internal
```

## 5. 通信和权限

所有路径使用 /api/v1 前缀。请求体和响应使用 UTF-8 JSON。登录成功后携带 `Authorization: Bearer <token>`。服务端从会话恢复身份，按请求检查账号状态、角色和凭据是否变化。会话有效期两小时。失败登录按账号和直连来源限流，代理后的客户端共享代理地址。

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
