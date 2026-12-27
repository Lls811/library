# 源码阅读与架构速览

第一次打开仓库时，先选一条运行路径，再从具体操作追到数据库。部署见[网络版指南](./network.md)，详细分层见[架构说明](./architecture.md)。

## 0. 先记住三句话

1. 单机入口是 `src/main.cpp`，网络客户端和服务端分别从 `src/network/client_main.cpp`、`src/server/main.cpp` 启动。
2. 界面通过 `ServiceRegistry` 调用服务。单机版注入实际服务，网络版注入远程代理，服务端根据令牌还原操作者。
3. 应用服务执行规则，通过仓储接口操作数据。测试可用 `InMemoryStore` 替换 MySQL 实现。

## 1. 目录结构说明

### 1.1 目录树

```text
BooksManagementSystem/
├── CMakeLists.txt
├── docs/                      文档和架构图
├── scripts/                   单机启动与网络版打包
├── sql/                       初始化脚本
├── src/
│   ├── main.cpp               单机与兼容入口
│   ├── network/               客户端入口、启动与 JSON 编解码
│   ├── server/                服务端入口与 API
│   ├── presentation/          mainwindow、pages、dialogs、style、widgets
│   ├── application/           应用服务、contracts、dto、ports
│   ├── domain/                业务模型与密码策略
│   ├── common/                会话、版本与结果类型
│   └── infrastructure/        装配、config、mysql、repositories、remote
├── tests/                     服务、页面、配置和网络测试
└── third_party/httplib/       服务端 HTTP 库
```

### 1.2 根目录、构建与运维文件

| 路径 | 用途 |
|---|---|
| `.gitignore` | 忽略 `build*/`、`*.exe`、Qt/IDE 生成文件等 |
| `CMakeLists.txt` | 定义领域、应用、数据库、网络与 UI 库，生成 `BooksManagementSystem`、`LibraryClient`、`LibraryServer` 及 13 个默认测试目标 |
| `README.md` | 项目简介、快速开始、架构概览、文档索引 |
| `scripts/package_network.ps1` | 分别打包服务端与客户端，部署见 [network.md](./network.md) |
| `scripts/run_library.ps1` | 定位并启动 `build` 下的 `Books Management System.exe`，不再需要环境变量 |
| `sql/library_mvp.sql` | 建库建表（16 张表）并写入演示公告；表清单见 [database.md](./database.md) |
| `docs/architecture.md` | 架构主文档：总体架构、构建依赖、分层职责、授权/查询/事务/同步机制、架构边界 |
| `docs/database.md` | 数据库初始化、连接配置、表职责与 ER、迁移、事务并发、多客户端刷新 |
| `docs/modules.md` | 图书 / 借阅 / 用户 / 统计等业务域的页面、服务、仓储、规则与测试清单 |
| `docs/collaboration.md` | 责任域、接口变更流程、Git/PR 规范、评审与验证门槛 |
| `docs/project_presentation.md` | 答辩与演示指南 |
| `docs/code_reading_guide.md` | 本文：目录、架构图、类图、启动流程、阅读路线 |

### 1.3 `src/common/`：公共类型（无业务逻辑）

| 文件 | 用途 |
|---|---|
| `ErrorCode.h` | 错误码：`None`、`Unspecified`、`Validation`、`NotFound`、`Conflict`、`Unauthenticated`、`Forbidden`、`Persistence`、`Unavailable` |
| `OperationResult.h` | 写操作结果 `{ok, message, code}`，提供 `success()` / `failure()` 工厂方法 |
| `Pagination.h` | `PageRequest`（页码、页大小，默认 20、最大 100）与 `PageResult<T>` |
| `QueryResult.h` | 读操作结果模板：`ok`、`code`、`message`、`items`、`totalItems`、`request`，以及 `loadAllPages()` |
| `Session.h` | 登录会话：`authenticated`、`userId`、`username`、`displayName`、`ClientType`、`WorkerRole`、`isSuperAdmin` |
| `ApplicationContext.h` | 在主窗口中保存当前 `Session`，提供 `setSession()` / `logout()` / `switchClient()` |
| `DataRevisions.h` | 四个数据域的版本号：`core`、`settings`、`notices`、`audit`，用于多客户端同步 |

### 1.4 `src/domain/`：领域模型与安全策略

| 文件 | 用途 |
|---|---|
| `Book.h` | `Book`（含书名、作者、分类、总量、可借、出版社、ISBN、简介、标签、下架标记等）与 `Library::Kind` 分类模型 |
| `Loan.h` | `Loan` 借阅记录、`Reservation` 预约记录、`ReservationState` 预约状态枚举 |
| `User.h` | `Reader` 读者、`Worker` 馆员、`WorkerRole` 角色枚举 |
| `AccountSecurity.h` / `.cpp` | 随机盐生成、PBKDF2-HMAC-SHA256 哈希与密码校验（只此一份实现，登录和管理页面共用） |

### 1.5 `src/application/`：应用服务与接口

| 文件 | 用途 |
|---|---|
| `AuthApplicationService.*` | 登录认证、本人密码确认，实现 `IAuthorizationService` 的全部权限判断 |
| `Authorization.h` | `IAuthorizationService` 权限策略接口与 `requirePermission()` 辅助函数 |
| `BookApplicationService.*` | 图书与分类：搜索/分页、新增、编辑、下架/恢复、删除、分类维护；同时实现 `IBookService` 与 `IKindService` |
| `LoanApplicationService.*` | 借书、还书、续借、预约/取消、借阅查询与概览、逾期与罚金计算；实现 `IBorrowService` |
| `UserApplicationService.*` | 读者与馆员账号维护，实现 `IUserService` 与 `IWorkerService` |
| `StatisticsApplicationService.*` | 统计汇总、近 N 天借阅趋势、热门图书/分类；实现 `IStatisticsService` |
| `SettingsApplicationService.*` | 系统设置读写与校验，实现 `IInformationService`；向借阅服务提供借期/续借/罚金规则 |
| `NoticeApplicationService.*` | 公告增删改、发布/下架 |
| `AuditApplicationService.*` | 操作日志写入、查询、清空 |
| `DashboardApplicationService.*` | 首页读模型：把统计仓储的数据组装成 `DashboardSnapshot` |
| `NotificationApplicationService.*` | 通知读模型：公告 + 逾期/到期提醒，组装成 `NotificationSnapshot` |
| `ApplicationServices.h` | `ServiceRegistry`：把 10 个 `I*Facade` 服务契约以引用形式暴露给表现层，本地/远程装配可互换 |
| `contracts/PresentationContracts.h` | 表现层服务门面：`IAuthFacade`、`IBookFacade`、`ILoanFacade`、`IUserFacade`、`IStatisticsFacade`、`ISettingsFacade`、`INoticeFacade`、`IAuditFacade`、`IDashboardFacade`、`INotificationFacade` |
| `contracts/PresentationTypes.h` | 契约使用的查询条件与读模型：`BookQuery`、`BorrowQuery`、`LoanView`、`LoanOverview`、`WorkerQuery`、`WorkerSummary`、`StockSummary` 等 |
| `contracts/ServiceContracts.h` | 面向业务域的服务接口：`IBookService`、`IKindService`、`IBorrowService`、`IWorkerService`、`IUserService`、`IInformationService`、`IStatisticsService` |
| `ports/Repositories.h` | 仓储端口接口（11 个 `I*Repository`）与 `AuthenticationAccount`；是应用层与数据库之间唯一的契约 |
| `dto/*.h` | 读模型/数据传输对象：`AuditRecord`、`DashboardSnapshot`、`NoticeRecord`、`NotificationSnapshot`、`Statistics`、`SystemInformation` |

### 1.6 `src/infrastructure/`：MySQL 与组合根

| 文件 | 用途 |
|---|---|
| `remote/RemoteServiceRegistry.*` | 远程代理，使用 Qt Network 发送请求并解析 JSON 结果 |
| `ApplicationServices.*` | **组合根**：持有连接、10 个仓储和 10 个应用服务；`initialize()` 负责连库、迁移、重载设置，`registry()` 返回服务引用集合 |
| `config/ConnectionSettings.*` | 首次运行向导保存的连接参数持久化（QSettings INI + Windows DPAPI 加密密码） |
| `mysql/MySqlConnection.*` | 服务端只读环境变量。单机版优先按已保存配置建立 `QMYSQL` 连接（默认库 `library_mvp`），无配置时兼容回退 `LIBRARY_DB_*` 环境变量 |
| `mysql/MigrationManager.*` | 启动时幂等建表、补缺失字段/外键、初始化 `data_revisions`，兼容旧库 |
| `mysql/DataRevisions.*`、`DataRevisionReader.h` | 读取 `data_revisions` 表得到 `DataRevisions` |
| `mysql/DatabaseRevisionWatcher.*` | 独立线程中的 `QObject`：每 2000ms 轮询版本号，发出 `revisionsChanged` / `errorOccurred` / `recovered` |
| `mysql/DatabaseTransaction.h` | RAII 事务封装：构造时开启，析构时未提交自动回滚 |
| `repositories/MySqlRepositoryBase.*` | 仓储公共基类：提供 `db()`、错误构造、`checkReady()`、`lockCoreRevision()`、`incrementRevision()` |
| `repositories/MySqlBookRepository.*` | 实现 `IBookRepository` 与 `IKindRepository` |
| `repositories/MySqlLoanRepository.*` | 实现 `ILoanRepository` 与 `IReservationRepository`（借还/预约事务都在这里） |
| `repositories/MySqlUserRepository.*` | 实现 `IReaderRepository` 与 `IUserRepository` |
| `repositories/MySqlAuthenticationRepository.*` | 实现 `IAuthenticationRepository`（按用户名查账号、记录登录；单独持有 `MySqlConnection&`，不继承基类） |
| `repositories/MySqlSystemRepository.*` | 实现 `ISettingsRepository`、`INoticeRepository`、`IAuditRepository`、`IStatisticsRepository` |

### 1.7 `src/presentation/`：Qt 界面

| 文件 | 用途 |
|---|---|
| `mainwindow/mainwindow.h` | `MainWindow` 声明：导航、页面栈、会话、`ServiceRegistry` |
| `mainwindow/mainwindow.cpp` | 主窗口构造与样式的设置、`loadData()`、多端同步处理、`buildLoginPage()`、`buildMainPage()`（页面创建 + 信号连接 + 权限显隐）、首页/通知、`showPage()` |
| `mainwindow/mainwindow_auth.cpp` | `login()`、`logout()`、`changeOwnPassword()` |
| `mainwindow/mainwindow_books.cpp` | `refreshBooks()`：刷新目录、详情、图书管理、分类管理页 |
| `mainwindow/mainwindow_circulation.cpp` | `refreshLoans()`：刷新借阅页和首页概览 |
| `mainwindow/mainwindow.ui` | Qt Designer 骨架文件；当前主界面全部由代码构建，此文件未被引用 |
| `pages/loginpage.*` | 登录页：收集用户名/密码，发出 `loginRequested`，不直接调用认证服务 |
| `pages/dashboardpage.*` | 首页：渲染 `DashboardSnapshot`（指标、分类、推荐），用信号请求跳转 |
| `pages/bookspage.*` | 图书目录（读者浏览）：按分类、关键字、可借筛选，发出 `bookSelected` |
| `pages/bookdetailpage.*` | 图书详情：显示元数据、简介、可借状态，发出借阅/预约/返回/相关图书请求 |
| `pages/bookpage.*` | 图书管理（仅馆员）：查询、筛选、新增、编辑、下架/恢复、删除、右侧详情 |
| `pages/kindpage.*` | 分类管理：新增、编辑、停用/启用、删除，显示各分类图书数 |
| `pages/borrowpage.*` | 借阅页：读者侧为“我的图书馆”，馆员侧为“借阅管理”；借还续借预约、查询筛选、概览、历史 |
| `pages/readermanagementpage.*` | 读者账号管理：搜索、新增、编辑、启停、黑名单、修改密码 |
| `pages/workermanagementpage.*` | 人员管理（管理员使用）：搜索、新增、编辑、启停、改密、角色设置 |
| `pages/statisticspage.*` | 统计看板：指标卡、趋势图、Top 榜 |
| `pages/settingspage.*` | 系统设置：馆名、开关馆时间、借期、续借次数、逾期罚金 |
| `pages/noticespage.*` | 公告管理：新增、编辑、删除、发布/下架 |
| `pages/auditpage.*` | 操作日志：过滤、分页展示、清空 |
| `style/presentationstyle.h` | 统计/设置/公告/日志页共用的样式表、按钮与状态条工厂 |
| `widgets/mainwindow_ui.h` | 通用控件工厂：`createButton`、`createTable`、`setRow` |

### 1.8 `tests/`：测试与测试替身

| 文件 | 用途 |
|---|---|
| `network/network_test.cpp` | 网络编解码、远程代理和客户端联调 |
| `network/integration.py` | 启动临时 MySQL、服务端和客户端，验证跨进程行为 |
| `application/presentation_contracts_test.cpp` | 服务接口与两种装配方式 |
| `database/connection_settings_test.cpp` | 单机数据库配置持久化 |
| `support/inmemorystore.h` | 测试用内存仓储 `InMemoryStore`，同时实现全部仓储端口，供各服务测试直接使用 |
| `application_contracts_test.cpp` | 公共契约测试：分页边界、偏移计算等 |
| `application/authapplicationservice_test.cpp` | 认证与权限测试：登录失败、权限矩阵、会话 |
| `application/application_quality_test.cpp` | 质量回归：未授权写入、读者自助规则、读失败传播、分页不截断、读模型、故障注入 `FaultyStore` |
| `database/mysql_connection_test.cpp` | 真实 MySQL 连接集成测试，默认关闭（`LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS=ON` 才编译） |
| `pages/page_widgets_test.cpp` | 首页/读者/馆员页面控件测试（offscreen） |
| `team1_books/book_service_test.cpp` | 图书/分类服务：字段保存、分页与下架恢复、分类改名冲突 |
| `team1_books/book_pages_test.cpp` | 图书目录、筛选、搜索、空状态、详情页与借阅按钮权限 |
| `team2_circulation/borrow_service_test.cpp` | 借还续借预约、库存/队列/规则、错误码与权限 |
| `team2_circulation/borrow_page_test.cpp` | 借阅页视图、筛选、概览、成功/失败信号 |
| `team3_users/user_service_test.cpp` | 读者/馆员账号、密码、角色与权限 |
| `team4_statistics/statistics_test.cpp` | 统计汇总、趋势、Top 与权限 |

### 1.9 分层职责与依赖规则

| 层 | 目录 | 职责 | 允许依赖 | 禁止 |
|---|---|---|---|---|
| 业务页面 | `src/presentation/pages/` | 渲染、输入校验（格式）、收集用户意图、显示结果 | `application`、`common`、`domain` 值类型 | 包含 `infrastructure/`、`<QSql*>`、SQL |
| 应用层 | `src/application/` | 用例编排、业务规则、授权、读模型、调用端口 | `domain`、`common`、自身 `ports/contracts/dto` | 依赖 `infrastructure`、具体仓储类 |
| 领域层 | `src/domain/` | 领域数据结构与安全算法 | Qt Core 值类型 | 业务编排 |
| 基础设施层 | `src/infrastructure/` | 连接、迁移、事务、仓储实现、依赖装配 | `application` 端口/DTO、`domain`、`common` | 操作 Qt 页面 |
| 公共层 | `src/common/` | 结果、分页、会话、错误码、版本 DTO | `domain/User.h`（角色枚举） | 业务规则 |
| 网络入口 | `src/network/`、`src/server/` | 客户端启动、传输、服务端鉴权与路由 | 客户端使用远程代理，服务端装配本地服务 | 在客户端保管数据库凭据 |

### 1.10 网络版入口

| 文件 | 建议设断点的位置 |
|---|---|
| [client_main.cpp](../src/network/client_main.cpp)、[ClientStartup.cpp](../src/network/ClientStartup.cpp) | `runRemoteClient()` 选择服务地址、构造代理、启动轮询 |
| [RemoteServiceRegistry.cpp](../src/infrastructure/remote/RemoteServiceRegistry.cpp)、[Json.cpp](../src/network/Json.cpp) | 登录、目录和封面异步请求，其他服务接口的请求与结果转换 |
| [server/main.cpp](../src/server/main.cpp) | 初始化数据库、设置 HTTP 工作线程、绑定地址和端口 |
| [Api.cpp](../src/server/Api.cpp) | 分发请求、恢复会话、校验权限、调用服务与记录审计 |

## 2. 真实架构图

### 2.1 运行时模块依赖

![网络与单机入口、应用服务、领域模型、仓储和 MySQL 的纵向分层](./architecture.png)

### 2.2 构建目标依赖（CMake）

[构建依赖图与库清单](./architecture.md#31-构建依赖图) 解释了为什么 `LibraryClient` 可以只部署 Qt 客户端运行库。排查依赖时，从目标的 `target_link_libraries` 开始逐层查找。

### 2.3 一次写操作的调用链

在 `BorrowPage` 找到 `borrowBook`，用下面的类图判断实际调用了哪个实现，再对照[借阅时序](./architecture.md#45-借阅与预约的分层调用)检查事务和错误返回。

## 3. 核心类关系图

### 3.1 同一借阅接口的两种实现

```mermaid
classDiagram
    class ILoanFacade {
        <<interface>>
        +borrowBook()
        +returnBook()
        +renewBook()
    }
    BorrowPage --> ILoanFacade : 调用
    ILoanFacade <|.. LoanApplicationService : 本地
    ILoanFacade <|.. RemoteServiceRegistry : 远程
```

`RemoteServiceRegistry` 将借阅请求发往 `POST /api/v1/loans/borrow`。服务端完成身份检查后，调用自己的 `LoanApplicationService`。单机版在当前进程直接调用该服务。

### 3.2 仓储接口与实现

```mermaid
classDiagram
    LoanApplicationService --> ILoanRepository : 借还
    LoanApplicationService --> IReservationRepository : 预约
    ILoanRepository <|.. MySqlLoanRepository
    IReservationRepository <|.. MySqlReservationRepository
```

`Infrastructure::ApplicationServices` 持有连接、仓储和服务，通过构造函数注入依赖。两个仓储的实现都在 [MySqlLoanRepository.cpp](../src/infrastructure/repositories/MySqlLoanRepository.cpp)。

### 3.3 主窗口如何取得服务

```mermaid
classDiagram
    MainWindow *-- ServiceRegistry
    ServiceRegistry --> ILoanFacade : 借阅接口
    ServiceRegistry --> IRemoteSession : 可选
    MainWindow --> BorrowPage : 创建并传入接口
```

图中只展开十个服务接口中的借阅接口。`IRemoteSession` 为网络模式额外提供异步登录、目录和封面请求，以及注销、本人改密等操作。

### 3.4 关系清单

| 关系 | 例子 | 说明 |
|---|---|---|
| 接口实现 | `BookApplicationService : IBookService, IKindService` | 一个应用服务可同时实现多个业务契约 |
| 接口实现 | `UserApplicationService : IUserService, IWorkerService` | 读者与馆员共用一套账号规则 |
| 接口实现 | `MySql*Repository : I*Repository` | 应用层端口由基础设施实现，测试用 `InMemoryStore` 替换 |
| 服务实现接口 | `AuthApplicationService : IAuthorizationService` | 权限策略与应用服务同源，避免两处规则不一致 |
| 组合/拥有 | `MainWindow` 拥有 13 个页面与 `ServiceRegistry`；`ApplicationServices` 拥有连接、仓储、服务 | 生命周期由上层控制 |
| 依赖注入 | 应用服务构造函数接收 `I*Repository&`、`const IAuthorizationService&`、`const IInformationService*` | 组合根 `ApplicationServices` 完成注入 |
| 调用 | 页面 → 应用服务 → 仓储端口 → 仓储实现 → MySQL | 本地典型业务调用链 |
| 信号/槽 | 页面 → `MainWindow`（`booksChanged`、`loansChanged`、`kindsChanged`、`statusMessage` 等） | 页面不直接刷新别的页面 |
| 继承 | 仓储类 `protected MySqlRepositoryBase` | 复用事务/版本/错误处理 |
| 组合根 | `src/main.cpp` | 单机装配，网络入口见第 1.10 节 |

---

## 4. 程序启动流程图

### 4.1 从入口到主界面

```mermaid
flowchart TB
    Desktop["BooksManagementSystem"] --> Mode{"远程模式？"}
    Mode -->|否| Local["读取配置并初始化 MySQL"]
    Local --> Registry["装配本地服务"]
    Mode -->|是| Remote["选择地址并创建远程代理"]
    Client["LibraryClient"] --> Remote
    Remote --> Window["注入注册表并显示登录页"]
    Registry --> Window
    Window --> Home["认证成功后按角色加载页面"]
```

`LibraryServer` 单独启动。服务端会读取数据库环境变量、执行迁移，然后开始监听。可以先检查 `GET /api/v1/health`，再打开客户端。

### 4.2 登录时序

```mermaid
sequenceDiagram
    participant W as 主窗口
    participant P as 远程代理
    participant S as 服务端
    W->>P: loginAsync
    P->>S: POST /auth/login
    S->>S: 验证凭据和账号状态
    alt 登录成功
        S-->>P: 令牌与身份
        P-->>W: 返回会话
        W->>W: 按角色构建页面
    else 登录失败
        S-->>P: 错误响应
        P-->>W: 显示失败原因
    end
```

本地登录在 [mainwindow_auth.cpp](../src/presentation/mainwindow/mainwindow_auth.cpp) 中调用认证接口，进入 `AuthApplicationService::authenticate`，省去 HTTP 和令牌处理。

### 4.3 关键分支与细节

- 单机启动时，连接、迁移、设置加载或首次读取版本失败，窗口会收到失败结果，后台线程不会启动。
- 单机版的 `DatabaseRevisionWatcher` 在独立线程中运行，退出前由 `main()` 停止并等待线程结束。
- 网络版登录后由 `ClientStartup.cpp` 的定时器发起版本查询。会话过期时重建登录窗口，其他网络错误会延长下一次轮询间隔。
- 重点对照 `MainWindow::syncRemoteChanges` 和[版本刷新表](./architecture.md#46-多客户端版本同步)，看同一个界面如何处理两种来源的版本号。

## 5. 业务学习路线

### 5.1 路线总览

第 0～3 站跑通程序并理解装配与身份。第 4～7 站可按图书、借阅、账号或运营选读。第 8～9 站用同步机制和回归测试验证理解。

### 5.2 分站阅读

#### 第 0 站：先跑起来（约 15 分钟）

读：`README.md`、`CMakeLists.txt`、`sql/library_mvp.sql`、`scripts/run_library.ps1`。

要搞清楚的事：

- 项目依赖 Qt（Core / Widgets / Sql / Network / Test / LinguistTools）与 MySQL，C++17；
- 网络版按[联调指南](./network.md)启动，客户端只填服务地址。单机版默认库名 `library_mvp`，连接参数由首次运行向导采集并保存在用户配置目录（`database.ini`），无配置时兼容 `LIBRARY_DB_*` 环境变量；
- 默认 13 个测试无需 MySQL。另有可选的真实连接测试和独立网络集成脚本。

```powershell
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

#### 第 1 站：公共类型与领域模型（约 30 分钟）

读：`src/common/ErrorCode.h` → `OperationResult.h` → `Pagination.h` → `QueryResult.h` → `Session.h` → `ApplicationContext.h` → `DataRevisions.h`；然后 `src/domain/Book.h`、`Loan.h`、`User.h`、`AccountSecurity.h/.cpp`。

带着问题读：

- 为什么写操作和读操作要用不同的结果类型？失败为什么不能返回空列表？
- `Session` 里放了角色，权限判断为什么不在 `Session` 里做？
- `ReservationState` 的状态机是什么（Waiting → Ready → Fulfilled / Cancelled）？
- 密码为什么要存 salt + hash，而不是明文？

#### 第 2 站：启动与装配（约 30 分钟）

网络版先读第 1.10 节中的入口。单机版读 `src/main.cpp` → `src/infrastructure/ApplicationServices.h/.cpp` → `MySqlConnection.*` → `MigrationManager.*` → `DatabaseRevisionWatcher.*`；再对照第 4 节的启动图。

要搞清楚的事：

- `ApplicationServices` 的成员初始化顺序：先仓储、再服务，谁依赖谁；
- `initialize()` 的三步：开连接 → 迁移 → 重载设置；
- 为什么 `main()` 向窗口传入 `ServiceRegistry`；
- 启动失败时哪些行为会退化（无同步线程、无法登录）。

#### 第 3 站：登录与授权（约 30 分钟）

读：`src/application/AuthApplicationService.h/.cpp` → `Authorization.h` → `src/infrastructure/repositories/MySqlAuthenticationRepository.*` → `src/presentation/pages/loginpage.*` → `src/presentation/mainwindow/mainwindow_auth.cpp`。

带着问题读：

- 一次登录要查哪些表？失败分支有哪些？
- `canManageBooks` / `canManageReaders` / `canManageWorkers` / `canViewStatistics` / `canActForReader` 分别对应什么角色？
- 导航项隐藏和按钮禁用只是体验，真正的拒绝在哪里？
- 管理员为什么不能停用当前登录账号（去 `UserApplicationService` 找）？

#### 第 4 站：图书与分类（约 45 分钟）

读：`src/application/BookApplicationService.h/.cpp` → `ports/Repositories.h` 中的 `IBookRepository`/`IKindRepository` → `src/infrastructure/repositories/MySqlBookRepository.*` → `src/presentation/pages/bookpage.*`、`kindpage.*`、`bookspage.*`、`bookdetailpage.*` → `tests/team1_books/`。

带着问题读：

- 关键字、分类、可借、含下架四个筛选条件在哪个函数里组合（`filteredBooks`）？
- 总量为什么不能小于已借出册数？“可借”怎么重算？
- 分类改名为什么需要同步更新图书？冲突（编码/名称重复）如何返回？
- 删除图书前有哪些保护（在借、历史）？
- 页面收到 `OperationResult` 失败后如何显示？

#### 第 5 站：借阅与预约（约 60 分钟）

读：`src/application/LoanApplicationService.h/.cpp` → `ports` 中的 `ILoanRepository`/`IReservationRepository` → `MySqlLoanRepository.*` → `borrowpage.*` → `tests/team2_circulation/`。

这是业务规则最密集的一站，建议分两遍：

1. 第一遍只读服务层：`borrowBook` / `returnBook` / `renewBook` / `reserveBook` / `cancelReservation` 的校验顺序；`BorrowRules` 从哪来；`LoanView` 的逾期/罚金怎么算；`searchLoans` 如何强制读者范围。
2. 第二遍读仓储实现：一次借书在事务里做了哪些写（借阅记录、库存、预约履约、版本号）；还书如何按队列把 `Waiting` 提升为 `Ready`；续借如何检查排队与上限。

#### 第 6 站：用户与馆员账号（约 40 分钟）

读：`UserApplicationService.*` → `MySqlUserRepository.*` → `MySqlAuthenticationRepository.*` → `readermanagementpage.*`、`workermanagementpage.*` → `tests/team3_users/`。

关注：

- 读者与馆员共享 `users` 表，`readers` / `workers` 是扩展表，角色在 `user_roles`；
- 新增读者/馆员时生成 salt/hash 的流程；密码至少 5 位；
- “管理员不能停用自己”“读者只能改自己密码”在哪个函数判断；
- `MySqlUserRepository` 为什么同时实现 `IReaderRepository` 与 `IUserRepository`。

#### 第 7 站：统计与系统运营（约 40 分钟）

读：`StatisticsApplicationService.*`、`SettingsApplicationService.*`、`NoticeApplicationService.*`、`AuditApplicationService.*`、`DashboardApplicationService.*`、`NotificationApplicationService.*` → `MySqlSystemRepository.*` → `dashboardpage.*`、`statisticspage.*`、`settingspage.*`、`noticespage.*`、`auditpage.*` → `tests/team4_statistics/`、`application_quality_test.cpp`。

关注：

- 系统设置如何反向影响借阅（`IInformationService` 注入 `LoanApplicationService`）；
- `DashboardSnapshot` / `NotificationSnapshot` 为什么在应用层组装而不是在页面拼；
- 馆员与管理员可查看统计，读者不能访问统计接口；
- 操作日志的写入触发点（单机版查看 `MainWindow::audit()`，网络版查看 `Api.cpp`）。

#### 第 8 站：多端同步与一致性（约 30 分钟）

读：`src/common/DataRevisions.h` → `src/infrastructure/mysql/DataRevisionReader.h`、`DataRevisions.*`、`DatabaseRevisionWatcher.*` → `MySqlRepositoryBase.*` 中的 `lockCoreRevision()` / `incrementRevision()` → `mainwindow.cpp` 的 `syncRemoteChanges()` → `docs/architecture.md` 4.6 节。

关注：

- 四个版本号分别代表什么；哪些写操作递增哪个版本；
- 接收端如何避免“版本没变也刷新”；
- 单机版为什么用独立线程与独立连接轮询，网络版如何在 `ClientStartup.cpp` 中处理超时和失效会话；
- 事务里如何防止并发写冲突（锁版本、`expected` 版本比对）。

#### 第 9 站：测试与扩展（约 30 分钟）

读：`tests/support/inmemorystore.h` → 任选一个服务测试（如 `team1_books/book_service_test.cpp`）→ `application/application_quality_test.cpp` 中的 `FaultyStore` → `docs/collaboration.md`、`docs/architecture.md` 第 7 节。

关注：

- 测试为什么不需要 MySQL（端口 + 内存实现）；
- 故障注入如何证明“失败不会伪装成空数据”；
- 新增功能时的顺序：端口/契约 → 应用服务 → 仓储实现 → 页面 → 测试 → 文档。

### 5.3 按任务的快捷路线

| 我想…… | 先读 | 再看 |
|---|---|---|
| 改登录流程 | `AuthApplicationService.cpp`、`mainwindow_auth.cpp` | `MySqlAuthenticationRepository.cpp`、`loginpage.cpp` |
| 给图书加字段 | `domain/Book.h`、`MySqlBookRepository.cpp`、`BookApplicationService.cpp` | `BookPage` / `BooksPage` / `BookDetailPage`、`sql/library_mvp.sql`、`MigrationManager.cpp` |
| 改借阅规则 | `LoanApplicationService.cpp` 的 `borrowBook` / `returnBook` / `renewBook` | `MySqlLoanRepository.cpp`、`borrowpage.cpp`、`team2_circulation/` |
| 改页面样式 | 对应 `pages/*.cpp`、`style/*.qss` | `styleloader.cpp`、`styletokens.h` |
| 改数据库结构 | `sql/library_mvp.sql`、`MigrationManager.cpp` | 对应 `MySql*Repository.cpp`、`docs/database.md` |
| 加一个应用服务 | `application/ports/Repositories.h`、`application/ApplicationServices.h`、`application/contracts/PresentationContracts.h` | `infrastructure/ApplicationServices.cpp`、`RemoteServiceRegistry.*`、`ServiceRegistry`、`MainWindow` |
| 排查数据不刷新 | `mainwindow.cpp` 的 `refreshLoadedData` / `syncRemoteChanges` | `DatabaseRevisionWatcher.cpp`、`ClientStartup.cpp`、`GET /revisions` |
| 修某条业务规则 | 对应 `*ApplicationService.cpp` | 它依赖的端口、以及对应 `tests/` 用例 |

### 5.4 读源码的三个方法

1. **顺着一次调用走到底**：任选一个按钮（例如“借书”），从页面槽函数 → 应用服务 → 端口 → 仓储 → SQL，画出自己的调用链，再和第 2、3 节的图对照。
2. **把测试当规格说明**：`tests/` 里的每个用例名基本就是业务规则的一句话描述，先读用例再看实现，比逐行读实现快。
3. **先看接口再看实现**：`application/contracts/ServiceContracts.h` 和 `ports/Repositories.h` 定义了系统“能做什么”，实现细节可以按需再翻。

### 5.5 自测练习（可选）

1. 比较 `MainWindow::login()` 的本地和远程分支，说明服务端怎样确认用户身份；
2. 找到“读者只能给自己借书”是在哪一层、哪个函数强制执行的；
3. 找出“借书成功后库存减 1”发生在哪条 SQL 语句里，以及它如何与事务/版本号配合；
4. 给 `BookQuery` 增加一个 `author` 筛选条件，需要改哪些文件？（提示：端口签名、仓储 SQL、页面控件、测试）
5. 用 `InMemoryStore` 写一个“分类停用后不能新增图书”的测试，需要构造哪些数据？

### 5.6 术语表

| 术语 | 含义 |
|---|---|
| `Session` | 一次登录的会话：用户编号、账号、显示名、角色 |
| `WorkerRole` | 读者 / 馆员 / 管理员 |
| `Book` / `Kind` | 图书 / 分类（`books`、`kinds` 表） |
| `Loan` / `Reservation` | 借阅记录 / 预约（`loans`、`reservations` 表） |
| `Reader` / `Worker` | 读者 / 馆员账号（共享 `users` 表） |
| `OperationResult` | 写操作结果，带错误码 |
| `QueryResult<T>` | 读操作结果，带 `items`、`totalItems`、分页信息 |
| `I*Repository` | 仓储端口，应用层调用、基础设施实现 |
| `ServiceRegistry` | 10 个 `I*Facade` 引用和可选的 `IRemoteSession` 指针，由组合根注入主窗口，本地装配与远程装配共用 |
| `data_revisions` | 四个数据域的版本号表，用于多客户端同步 |
| `InMemoryStore` | 测试用内存仓储，实现全部端口 |
