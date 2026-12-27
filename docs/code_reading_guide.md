# 源码阅读与架构速览

本文面向第一次打开本仓库的读者，回答五个问题：

1. 仓库里每个目录、文件是干什么的；
2. 模块之间真实的依赖关系；
3. 核心类之间的继承、组合和调用关系；
4. 程序从 `main()` 到登录页、再到主界面的完整启动流程；
5. 按什么顺序读源码最省力。

> 内容以 `main` 分支源码为准（编写时为提交 `679b3a0`）。更细的设计论证、数据库细节和模块规则见
> [architecture.md](./architecture.md)、[database.md](./database.md)、[modules.md](./modules.md)。

## 0. 先记住三句话

- **依赖方向**：`presentation → application → domain`；`infrastructure` 实现 `application` 定义的端口；只有 `src/main.cpp` 同时接触基础设施和表现层。
- **结果类型**：写操作返回 `OperationResult`，读操作返回 `QueryResult<T>`；写操作必须把 `Session` 作为显式操作者传入。
- **职责边界**：页面不写 SQL、不写业务规则；应用服务不 `new` 具体仓储，全部通过构造函数注入。

---

## 1. 完整目录结构说明

### 1.1 目录树

```text
Books Management System/
├── .gitignore
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── architecture.md
│   ├── code_reading_guide.md      # 本文
│   ├── collaboration.md
│   ├── database.md
│   ├── modules.md
│   └── project_presentation.md
├── scripts/
│   └── run_library.ps1
├── sql/
│   └── library_mvp.sql
├── src/
│   ├── main.cpp
│   ├── common/
│   │   ├── ApplicationContext.h
│   │   ├── DataRevisions.h
│   │   ├── ErrorCode.h
│   │   ├── OperationResult.h
│   │   ├── Pagination.h
│   │   ├── QueryResult.h
│   │   └── Session.h
│   ├── domain/
│   │   ├── AccountSecurity.cpp
│   │   ├── AccountSecurity.h
│   │   ├── Book.h
│   │   ├── Loan.h
│   │   └── User.h
│   ├── application/
│   │   ├── ApplicationServices.h
│   │   ├── AuditApplicationService.cpp / .h
│   │   ├── AuthApplicationService.cpp / .h
│   │   ├── Authorization.h
│   │   ├── BookApplicationService.cpp / .h
│   │   ├── DashboardApplicationService.cpp / .h
│   │   ├── LoanApplicationService.cpp / .h
│   │   ├── NoticeApplicationService.cpp / .h
│   │   ├── NotificationApplicationService.cpp / .h
│   │   ├── SettingsApplicationService.cpp / .h
│   │   ├── StatisticsApplicationService.cpp / .h
│   │   ├── UserApplicationService.cpp / .h
│   │   ├── contracts/
│   │   │   ├── PresentationContracts.h
│   │   │   ├── PresentationTypes.h
│   │   │   └── ServiceContracts.h
│   │   ├── dto/
│   │   │   ├── AuditRecord.h
│   │   │   ├── DashboardSnapshot.h
│   │   │   ├── NoticeRecord.h
│   │   │   ├── NotificationSnapshot.h
│   │   │   ├── Statistics.h
│   │   │   └── SystemInformation.h
│   │   └── ports/
│   │       └── Repositories.h
│   ├── infrastructure/
│   │   ├── ApplicationServices.cpp / .h
│   │   ├── mysql/
│   │   │   ├── DatabaseRevisionWatcher.cpp / .h
│   │   │   ├── DatabaseTransaction.h
│   │   │   ├── DataRevisionReader.h
│   │   │   ├── DataRevisions.cpp / .h
│   │   │   ├── MigrationManager.cpp / .h
│   │   │   └── MySqlConnection.cpp / .h
│   │   ├── remote/
│   │   │   └── RemoteServiceRegistry.cpp / .h
│   │   └── repositories/
│   │       ├── MySqlAuthenticationRepository.cpp / .h
│   │       ├── MySqlBookRepository.cpp / .h
│   │       ├── MySqlLoanRepository.cpp / .h
│   │       ├── MySqlRepositoryBase.cpp / .h
│   │       ├── MySqlSystemRepository.cpp / .h
│   │       └── MySqlUserRepository.cpp / .h
│   └── presentation/
│       ├── mainwindow/
│       │   ├── mainwindow.cpp / .h
│       │   ├── mainwindow_auth.cpp
│       │   ├── mainwindow_books.cpp
│       │   ├── mainwindow_circulation.cpp
│       │   └── mainwindow.ui
│       ├── pages/
│       │   ├── auditpage.cpp / .h
│       │   ├── bookdetailpage.cpp / .h
│       │   ├── bookpage.cpp / .h
│       │   ├── bookspage.cpp / .h
│       │   ├── borrowpage.cpp / .h
│       │   ├── dashboardpage.cpp / .h
│       │   ├── kindpage.cpp / .h
│       │   ├── loginpage.cpp / .h
│       │   ├── noticespage.cpp / .h
│       │   ├── readermanagementpage.cpp / .h
│       │   ├── settingspage.cpp / .h
│       │   ├── statisticspage.cpp / .h
│       │   └── workermanagementpage.cpp / .h
│       ├── style/
│       │   └── presentationstyle.h
│       └── widgets/
│           └── mainwindow_ui.h
└── tests/
    ├── application_contracts_test.cpp
    ├── application/
    │   ├── application_quality_test.cpp
    │   └── authapplicationservice_test.cpp
    ├── database/
    │   └── mysql_connection_test.cpp
    ├── pages/
    │   └── page_widgets_test.cpp
    ├── support/
    │   └── inmemorystore.h
    ├── team1_books/
    │   ├── book_pages_test.cpp
    │   └── book_service_test.cpp
    ├── team2_circulation/
    │   ├── borrow_page_test.cpp
    │   └── borrow_service_test.cpp
    ├── team3_users/
    │   └── user_service_test.cpp
    └── team4_statistics/
        └── statistics_test.cpp
```

> 说明：`*.cpp / *.h` 表示一对同名实现与声明文件；目录树中路径均相对于仓库根目录。

### 1.2 根目录、构建与运维文件

| 路径 | 用途 |
|---|---|
| `.gitignore` | 忽略 `build*/`、`*.exe`、Qt/IDE 生成文件等 |
| `CMakeLists.txt` | 定义领域、应用、数据库、网络与 UI 库，生成 `BooksManagementSystem`、`LibraryClient`、`LibraryServer` 及 13 个默认测试目标 |
| `README.md` | 项目简介、快速开始、架构概览、文档索引 |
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
| `Session.h` | 登录会话：`authenticated`、`userId`、`username`、`displayName`、`ClientType`、`WorkerRole` |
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
| `infrastructure/remote/RemoteServiceRegistry.*` | 网络客户端实现。使用 Qt Network 发送请求并解析 JSON 结果 |
| `contracts/ServiceContracts.h` | 面向业务域的服务接口：`IBookService`、`IKindService`、`IBorrowService`、`IWorkerService`、`IUserService`、`IInformationService`、`IStatisticsService` |
| `ports/Repositories.h` | 仓储端口接口（11 个 `I*Repository`）与 `AuthenticationAccount`；是应用层与数据库之间唯一的契约 |
| `dto/*.h` | 读模型/数据传输对象：`AuditRecord`、`DashboardSnapshot`、`NoticeRecord`、`NotificationSnapshot`、`Statistics`、`SystemInformation` |

### 1.6 `src/infrastructure/`：MySQL 与组合根

| 文件 | 用途 |
|---|---|
| `ApplicationServices.*` | **组合根**：持有连接、10 个仓储和 10 个应用服务；`initialize()` 负责连库、迁移、重载设置，`registry()` 返回服务引用集合 |
| `config/ConnectionSettings.*` | 首次运行向导保存的连接参数持久化（QSettings INI + Windows DPAPI 加密密码） |
| `mysql/MySqlConnection.*` | 优先按已保存配置建立 `QMYSQL` 连接（默认库 `library_mvp`），无配置时兼容回退 `LIBRARY_DB_*` 环境变量 |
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
| `pages/bookpage.*` | 图书管理（馆员/管理员）：查询、筛选、新增、编辑、下架/恢复、删除、右侧详情 |
| `pages/kindpage.*` | 分类管理：新增、编辑、停用/启用、删除，显示各分类图书数 |
| `pages/borrowpage.*` | 借阅页：读者侧为“我的图书馆”，馆员侧为“借阅管理”；借还续借预约、查询筛选、概览、历史 |
| `pages/readermanagementpage.*` | 读者账号管理：搜索、新增、编辑、启停、黑名单、修改密码 |
| `pages/workermanagementpage.*` | 馆员账号管理：搜索、新增、编辑、启停、改密、角色设置 |
| `pages/statisticspage.*` | 统计看板：指标卡、趋势图、Top 榜 |
| `pages/settingspage.*` | 系统设置：馆名、开关馆时间、借期、续借次数、逾期罚金 |
| `pages/noticespage.*` | 公告管理：新增、编辑、删除、发布/下架 |
| `pages/auditpage.*` | 操作日志：过滤、分页展示、清空 |
| `style/presentationstyle.h` | 统计/设置/公告/日志页共用的样式表、按钮与状态条工厂 |
| `widgets/mainwindow_ui.h` | 通用控件工厂：`createButton`、`createTable`、`setRow` |

### 1.8 `tests/`：测试与测试替身

| 文件 | 用途 |
|---|---|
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
| 表现层 | `src/presentation/` | 渲染、输入校验（格式）、收集用户意图、显示结果 | `application`、`common`、`domain` 值类型 | 包含 `infrastructure/`、`<QSql*>`、SQL |
| 应用层 | `src/application/` | 用例编排、业务规则、授权、读模型、调用端口 | `domain`、`common`、自身 `ports/contracts/dto` | 依赖 `infrastructure`、具体仓储类 |
| 领域层 | `src/domain/` | 领域数据结构与安全算法 | Qt Core 值类型 | 业务编排 |
| 基础设施层 | `src/infrastructure/` | 连接、迁移、事务、仓储实现、依赖装配 | `application` 端口/DTO、`domain`、`common` | 操作 Qt 页面 |
| 公共层 | `src/common/` | 结果、分页、会话、错误码、版本 DTO | `domain/User.h`（角色枚举） | 业务规则 |
| 入口 | `src/main.cpp` | 装配、启动同步线程、创建主窗口 | 基础设施 + 表现层 | 业务规则 |

---

## 2. 真实架构图

### 2.1 运行时模块依赖

```mermaid
flowchart TB
    Main["src/main.cpp"]

    subgraph PRES["presentation（Qt 表现层）"]
        MW["MainWindow<br/>导航 / 页面编排 / 事件转发"]
        Pages["Pages ×13<br/>登录、首页、图书、借阅、用户、统计、设置、公告、日志"]
    end

    subgraph APP["application（应用层）"]
        Registry["ServiceRegistry<br/>ApplicationServices.h"]
        Services["10 个 *ApplicationService"]
        Authz["IAuthorizationService<br/>Authorization.h"]
        Contracts["contracts + dto"]
        Ports["ports/Repositories.h<br/>11 个仓储端口"]
    end

    subgraph DOM["domain（领域层）"]
        Models["Book / Kind / Loan / Reservation<br/>Reader / Worker / WorkerRole"]
        Sec["AccountSecurity"]
    end

    subgraph COM["common（公共层）"]
        Types["Session / OperationResult / QueryResult<br/>ErrorCode / Pagination / DataRevisions / ApplicationContext"]
    end

    subgraph INF["infrastructure（基础设施层）"]
        Root["ApplicationServices（组合根）"]
        Repos["MySql*Repository ×10"]
        Infra["MySqlConnection / MigrationManager / DatabaseTransaction<br/>DataRevisions / DatabaseRevisionWatcher"]
    end

    DB[("MySQL<br/>library_mvp")]

    Main -->|"new + initialize()"| Root
    Main -->|"注入 ServiceRegistry + 启动结果"| MW
    Main -->|"启动 / 停止同步线程"| Infra
    Infra -.->|"revisionsChanged / errorOccurred / recovered 信号"| MW
    Root -->|"创建并持有"| Repos
    Root -->|"创建并持有"| Services
    Repos -.->|"实现端口"| Ports
    Repos --> Infra
    Infra --> DB
    MW --> Pages
    MW --> Services
    Pages -->|"调用 + Session"| Services
    Registry -.->|"暴露服务引用"| Services
    Services --> Authz
    Services --> Contracts
    Services --> Ports
    Services --> Models
    Services --> Types
    Authz --> Types
    Models --> Types
    Infra --> Types
```

**图中的关键事实**

- 表现层**不包含** `infrastructure/` 头文件，它通过 `ServiceRegistry` 拿到 `I*Facade` 服务契约的引用；
- 应用服务只认识 `ports/Repositories.h` 里的接口，不知道 `MySql*Repository` 的存在；
- 仓储实现由基础设施层创建，再经构造函数注入应用服务；`ApplicationServices` 是唯一的装配点；
- 同步线程只向 `MainWindow` 发信号，由主窗口决定刷新哪些页面（`syncRemoteChanges`）。

### 2.2 构建目标依赖（CMake）

```mermaid
flowchart LR
    D["library_domain<br/>domain/AccountSecurity.cpp"]
    A["library_application<br/>application/*.cpp"]
    I["library_infrastructure<br/>infrastructure/**"]
    C["library_core（INTERFACE）<br/>聚合链接依赖"]
    APP["BooksManagementSystem<br/>main.cpp + presentation/**"]
    T["13 个测试目标<br/>tests/**"]

    APP -->|"链接"| C
    T -->|"链接"| C
    C -->|"聚合"| I
    C -->|"聚合"| A
    C -->|"聚合"| D
    I -->|"依赖应用端口"| A
    A -->|"依赖领域"| D
```

> 箭头表示“依赖方向”。`library_core` 只是 `INTERFACE` 目标，不产生独立库；`library_application` 不链接 `library_infrastructure`，这条构建依赖保证了分层不会被反转。

| CMake 目标 | 源文件 | 说明 |
|---|---|---|
| `library_domain` | `src/domain/AccountSecurity.cpp` | 领域/安全实现 |
| `library_application` | `src/application/*.cpp` | 纯应用逻辑，可用内存仓储独立测试 |
| `library_infrastructure` | `src/infrastructure/**` | MySQL、仓储、组合根、版本监视器 |
| `library_core` | 无（`INTERFACE`） | 供可执行程序和测试链接的聚合入口 |
| `BooksManagementSystem` | `src/main.cpp` + `src/presentation/**` | 桌面应用 |
| 测试目标 | `tests/**` | 默认 13 个；MySQL 集成测试按选项追加 |

### 2.3 一次写操作的调用链

```mermaid
sequenceDiagram
    participant U as 用户
    participant P as Page
    participant S as ApplicationService
    participant A as IAuthorizationService
    participant R as Repository 端口
    participant M as MySql*Repository
    participant DB as MySQL

    U->>P: 点击按钮
    P->>S: 写方法(session, 参数)
    S->>A: canManageXxx(session)
    A-->>S: bool
    alt 未登录或无权限
        S-->>P: OperationResult(ok=false, Unauthenticated/Forbidden)
    else 有权限
        S->>R: 校验所需的读取（findById、bookCount 等）
        R->>M: 调用实现
        M->>DB: SELECT
        DB-->>M: 行数据
        M-->>S: OperationResult
        S->>R: save / borrow / returnBook / ...
        R->>M: 调用实现
        M->>DB: 事务内写入 + data_revisions 递增
        DB-->>M: 成功
        M-->>S: OperationResult
        S-->>P: OperationResult(ok=true, message)
    end
    P-->>U: 刷新页面 / 状态栏提示
```

---

## 3. 核心类关系图

### 3.1 服务与接口（application + contracts + ports）

```mermaid
classDiagram
    direction LR

    class IAuthorizationService {
    <<interface>>
}
    class AuthApplicationService {
        +authenticate()
        +verifyPassword()
        +canManageBooks()
        +canManageReaders()
        +canManageWorkers()
        +canViewStatistics()
        +canActForReader()
    }
    IAuthorizationService <|.. AuthApplicationService

    class IBookService {
    <<interface>>
}
    class IKindService {
    <<interface>>
}
    class IBorrowService {
    <<interface>>
}
    class IUserService {
    <<interface>>
}
    class IWorkerService {
    <<interface>>
}
    class IStatisticsService {
    <<interface>>
}
    class IInformationService {
    <<interface>>
}

    class BookApplicationService {
        +searchBooks()
        +searchAllBooks()
        +addBook()
        +updateBook()
        +archiveBook()
        +restoreBook()
        +removeBook()
        +queryKinds()
        +saveKind()
        +disableKind()
    }
    class LoanApplicationService {
        +borrowBook()
        +returnBook()
        +renewBook()
        +reserveBook()
        +cancelReservation()
        +searchLoans()
        +overview()
    }
    class UserApplicationService {
        +allReaders()
        +createReader()
        +saveReader()
        +createWorker()
        +saveWorker()
        +changeWorkerPassword()
    }
    class StatisticsApplicationService {
        +summary()
        +dailyBorrows()
        +topBooks()
        +topCategories()
    }
    class SettingsApplicationService {
        +reload()
        +information()
        +updateInformation()
    }
    class NoticeApplicationService {
        +all()
        +add()
        +update()
        +remove()
        +setPublished()
    }
    class AuditApplicationService {
        +record()
        +entries()
        +clear()
    }
    class DashboardApplicationService {
        +load()
    }
    class NotificationApplicationService {
        +load()
    }

    IBookService <|.. BookApplicationService
    IKindService <|.. BookApplicationService
    IBorrowService <|.. LoanApplicationService
    IUserService <|.. UserApplicationService
    IWorkerService <|.. UserApplicationService
    IStatisticsService <|.. StatisticsApplicationService
    IInformationService <|.. SettingsApplicationService

    class IBookRepository {
    <<interface>>
}
    class IKindRepository {
    <<interface>>
}
    class ILoanRepository {
    <<interface>>
}
    class IReservationRepository {
    <<interface>>
}
    class IReaderRepository {
    <<interface>>
}
    class IUserRepository {
    <<interface>>
}
    class IAuthenticationRepository {
    <<interface>>
}
    class ISettingsRepository {
    <<interface>>
}
    class INoticeRepository {
    <<interface>>
}
    class IAuditRepository {
    <<interface>>
}
    class IStatisticsRepository {
    <<interface>>
}

    AuthApplicationService --> IAuthenticationRepository
    BookApplicationService --> IBookRepository
    BookApplicationService --> IKindRepository
    BookApplicationService --> IAuthorizationService
    LoanApplicationService --> ILoanRepository
    LoanApplicationService --> IReservationRepository
    LoanApplicationService --> IBookRepository
    LoanApplicationService --> IReaderRepository
    LoanApplicationService --> IInformationService
    LoanApplicationService --> IAuthorizationService
    UserApplicationService --> IReaderRepository
    UserApplicationService --> IUserRepository
    UserApplicationService --> IAuthorizationService
    StatisticsApplicationService --> IStatisticsRepository
    StatisticsApplicationService --> IAuthorizationService
    SettingsApplicationService --> ISettingsRepository
    SettingsApplicationService --> IAuthorizationService
    NoticeApplicationService --> INoticeRepository
    NoticeApplicationService --> IAuthorizationService
    AuditApplicationService --> IAuditRepository
    AuditApplicationService --> IAuthorizationService
    DashboardApplicationService --> IStatisticsRepository
    NotificationApplicationService --> ILoanRepository
    NotificationApplicationService --> INoticeRepository
    NotificationApplicationService --> IBookRepository
```

> 读图要点：
> - `I*Service` 是业务域接口（`contracts/ServiceContracts.h`），`I*Facade` 是表现层服务门面（`contracts/PresentationContracts.h`），`I*Repository` 是仓储端口（`ports/Repositories.h`）；
> - `AuthApplicationService` 既是认证服务，也是其他服务依赖的权限策略（`IAuthorizationService`）；
> - `LoanApplicationService` 通过 `IInformationService` 读取借期/续借/罚金规则，实现类是 `SettingsApplicationService`（组合根里以 `&settingsService` 注入）；
> - `DashboardApplicationService`、`NotificationApplicationService`、`NoticeApplicationService`、`AuditApplicationService` 没有对应的 `I*Service` 业务接口，表现层直接使用具体类型。

### 3.2 基础设施：端口实现与组合根

```mermaid
classDiagram
    direction LR

    class ApplicationServices {
        +initialize()
        +registry()
    }
    class MySqlConnection
    class MySqlRepositoryBase
    class MySqlBookRepository
    class MySqlKindRepository
    class MySqlLoanRepository
    class MySqlReservationRepository
    class MySqlUserRepository
    class MySqlAuthenticationRepository
    class MySqlSettingsRepository
    class MySqlNoticeRepository
    class MySqlAuditRepository
    class MySqlStatisticsRepository
    class DatabaseRevisionWatcher

    class IBookRepository {
    <<interface>>
}
    class IKindRepository {
    <<interface>>
}
    class ILoanRepository {
    <<interface>>
}
    class IReservationRepository {
    <<interface>>
}
    class IReaderRepository {
    <<interface>>
}
    class IUserRepository {
    <<interface>>
}
    class IAuthenticationRepository {
    <<interface>>
}
    class ISettingsRepository {
    <<interface>>
}
    class INoticeRepository {
    <<interface>>
}
    class IAuditRepository {
    <<interface>>
}
    class IStatisticsRepository {
    <<interface>>
}

    IBookRepository <|.. MySqlBookRepository
    IKindRepository <|.. MySqlKindRepository
    ILoanRepository <|.. MySqlLoanRepository
    IReservationRepository <|.. MySqlReservationRepository
    IReaderRepository <|.. MySqlUserRepository
    IUserRepository <|.. MySqlUserRepository
    IAuthenticationRepository <|.. MySqlAuthenticationRepository
    ISettingsRepository <|.. MySqlSettingsRepository
    INoticeRepository <|.. MySqlNoticeRepository
    IAuditRepository <|.. MySqlAuditRepository
    IStatisticsRepository <|.. MySqlStatisticsRepository

    MySqlRepositoryBase <|-- MySqlBookRepository
    MySqlRepositoryBase <|-- MySqlKindRepository
    MySqlRepositoryBase <|-- MySqlLoanRepository
    MySqlRepositoryBase <|-- MySqlReservationRepository
    MySqlRepositoryBase <|-- MySqlUserRepository
    MySqlRepositoryBase <|-- MySqlSettingsRepository
    MySqlRepositoryBase <|-- MySqlNoticeRepository
    MySqlRepositoryBase <|-- MySqlAuditRepository
    MySqlRepositoryBase <|-- MySqlStatisticsRepository

    MySqlRepositoryBase --> MySqlConnection
    MySqlAuthenticationRepository --> MySqlConnection
    ApplicationServices *-- MySqlConnection : 拥有
    ApplicationServices *-- MySqlBookRepository : 拥有（共 10 个仓储）
    ApplicationServices --> MySqlAuthenticationRepository : 拥有
    DatabaseRevisionWatcher --> MySqlConnection : 独立连接
```

> 说明：
> - `MySqlRepositoryBase` 是被 `protected` 继承的公共基类，提供事务锁版本、递增版本、错误处理等能力；
> - `MySqlBookRepository.h` 同时声明 `MySqlBookRepository` 与 `MySqlKindRepository`，`MySqlLoanRepository.h` 同时声明两个借阅仓储，`MySqlSystemRepository.h` 同时声明四个系统仓储；
> - `MySqlAuthenticationRepository` 不继承基类，直接持有 `MySqlConnection&`，自己完成登录事务；
> - `ApplicationServices` 一共拥有 1 个连接、10 个仓储和 10 个应用服务（图中只画了代表，避免线条过多）。

### 3.3 表现层：MainWindow、页面与服务

```mermaid
classDiagram
    direction LR

    class MainWindow {
        +login()
        +logout()
        +refreshBooks()
        +refreshLoans()
        +syncRemoteChanges()
    }
    class ServiceRegistry
    class LoginPage
    class DashboardPage
    class BooksPage
    class BookDetailPage
    class BookPage
    class KindPage
    class BorrowPage
    class ReaderManagementPage
    class WorkerManagementPage
    class StatisticsPage
    class SettingsPage
    class NoticesPage
    class AuditPage

    class AuthApplicationService
    class BookApplicationService
    class LoanApplicationService
    class UserApplicationService
    class StatisticsApplicationService
    class SettingsApplicationService
    class NoticeApplicationService
    class AuditApplicationService
    class DashboardApplicationService
    class NotificationApplicationService

    MainWindow *-- ServiceRegistry : 保存引用集合
    MainWindow o-- LoginPage
    MainWindow o-- DashboardPage
    MainWindow o-- BooksPage
    MainWindow o-- BookDetailPage
    MainWindow o-- BookPage
    MainWindow o-- KindPage
    MainWindow o-- BorrowPage
    MainWindow o-- ReaderManagementPage
    MainWindow o-- WorkerManagementPage
    MainWindow o-- StatisticsPage
    MainWindow o-- SettingsPage
    MainWindow o-- NoticesPage
    MainWindow o-- AuditPage

    MainWindow --> AuthApplicationService : 登录与权限
    MainWindow --> BookApplicationService : 刷新目录
    MainWindow --> LoanApplicationService : 首页借阅规则
    MainWindow --> UserApplicationService : 启动检查账号
    MainWindow --> StatisticsApplicationService : 统计页
    MainWindow --> SettingsApplicationService : 借期与设置
    MainWindow --> NoticeApplicationService : 公告页
    MainWindow --> AuditApplicationService : audit()
    MainWindow --> DashboardApplicationService : 首页快照
    MainWindow --> NotificationApplicationService : 通知

    BookPage --> BookApplicationService
    KindPage --> BookApplicationService
    BorrowPage --> LoanApplicationService
    ReaderManagementPage --> UserApplicationService
    WorkerManagementPage --> UserApplicationService
    StatisticsPage --> StatisticsApplicationService
    SettingsPage --> SettingsApplicationService
    NoticesPage --> NoticeApplicationService
    AuditPage --> AuditApplicationService
```

> 三张不直接调用应用服务的页面：`DashboardPage` 由主窗口传入 `DashboardSnapshot`、`BooksPage` 与 `BookDetailPage` 由主窗口传入书目列表；
> 它们通过 Qt 信号（`bookSelected`、`borrowRequested`、`catalogRequested` 等）把用户意图交回 `MainWindow`，由主窗口调用服务或切换页面。
> `LoginPage` 同样只发出 `loginRequested` 信号，认证由 `MainWindow::login()` 调用 `AuthApplicationService` 完成。

### 3.4 关系清单

| 关系 | 例子 | 说明 |
|---|---|---|
| 接口实现 | `BookApplicationService : IBookService, IKindService` | 一个应用服务可同时实现多个业务契约 |
| 接口实现 | `UserApplicationService : IUserService, IWorkerService` | 读者与馆员共用一套账号规则 |
| 接口实现 | `MySql*Repository : I*Repository` | 应用层端口由基础设施实现，测试用 `InMemoryStore` 替换 |
| 服务实现接口 | `AuthApplicationService : IAuthorizationService` | 权限策略与应用服务同源，避免两处规则不一致 |
| 组合/拥有 | `MainWindow` 拥有 13 个页面与 `ServiceRegistry`；`ApplicationServices` 拥有连接、仓储、服务 | 生命周期由上层控制 |
| 依赖注入 | 应用服务构造函数接收 `I*Repository&`、`const IAuthorizationService&`、`const IInformationService*` | 组合根 `ApplicationServices` 完成注入 |
| 调用 | 页面 → 应用服务 → 仓储端口 → 仓储实现 → MySQL | 唯一的数据访问链 |
| 信号/槽 | 页面 → `MainWindow`（`booksChanged`、`loansChanged`、`kindsChanged`、`statusMessage` 等） | 页面不直接刷新别的页面 |
| 继承 | 仓储类 `protected MySqlRepositoryBase` | 复用事务/版本/错误处理 |
| 组合根 | `src/main.cpp` | 唯一同时 include 基础设施与表现层的地方 |

---

## 4. 程序启动流程图

### 4.1 从 `main()` 到主界面

```mermaid
flowchart TD
    A["main()<br/>src/main.cpp"] --> B["QApplication + 可选 QTranslator"]
    B --> C["ApplicationServices container<br/>构造函数中注入仓储与服务"]
    C --> D["container.initialize()"]
    D --> D1["ConnectionSettings::load()<br/>MySqlConnection::open() 加载 QMYSQL"]
    D1 --> D2["MigrationManager::migrate()<br/>幂等建表 / 补字段"]
    D2 --> D3["settingsService.reload()<br/>无记录时允许 NotFound"]
    D --> E{"启动成功?"}
    E -- "否" --> F["startup = failure<br/>不启动同步线程"]
    E -- "是" --> G["readDataRevisions()<br/>读取初始版本号"]
    G --> H["MainWindow w(registry, startup, revisions, error)"]
    F --> H
    H --> H1["loadData()<br/>失败时 dataLoaded=false 并提示"]
    H1 --> H2["buildLoginPage()<br/>QStackedWidget + LoginPage"]
    H2 --> I{"startup.ok 且无版本错误?"}
    I -- "是" --> J["QThread + DatabaseRevisionWatcher<br/>moveToThread，2000ms 轮询，连接信号"]
    I -- "否" --> K["跳过同步线程"]
    J --> L["w.show()"]
    K --> L
    L --> M["QApplication::exec()<br/>当前显示登录页"]
    M --> N["用户点击登录 → MainWindow::login()"]
    N --> O{"认证成功?"}
    O -- "否" --> P["QMessageBox 提示，停留在登录页"]
    O -- "是" --> Q["appContext.setSession(session)<br/>audit 记录登录"]
    Q --> R["buildMainPage()<br/>首次创建全部页面；再次登录只重建首页"]
    R --> S["按角色显示/隐藏导航项<br/>各页面 setSession / setManagementEnabled"]
    S --> T["refreshLoans() / refreshNotifications()"]
    T --> U["pages->setCurrentIndex(1)<br/>显示主界面"]
```

### 4.2 登录时序

```mermaid
sequenceDiagram
    actor U as 用户
    participant LP as LoginPage
    participant MW as MainWindow
    participant Auth as AuthApplicationService
    participant Repo as MySqlAuthenticationRepository
    participant DB as MySQL
    participant Svc as 其他应用服务
    participant Pages as 业务页面

    U->>LP: 输入用户名/密码并点击“登录”
    LP-->>MW: loginRequested()
    MW->>MW: dataLoaded? 否则提示无法登录
    MW->>Auth: authenticate(username, password, session)
    Auth->>Repo: findAccount(username)
    Repo->>DB: 查询 users / users_profile / workers / 角色
    DB-->>Repo: 账号行（含 salt、hash）
    Repo-->>Auth: AuthenticationAccount
    Auth->>Auth: 检查启用/黑名单 + 校验密码哈希
    Auth->>Repo: recordLogin(...)
    alt 认证失败
        Auth-->>MW: OperationResult(ok=false)
        MW-->>U: QMessageBox 提示
    else 认证成功
        Auth-->>MW: OperationResult(ok=true) + Session
        MW->>MW: appContext.setSession(session) + audit("登录")
        MW->>MW: buildMainPage()（首次创建全部页面）
        MW->>Svc: 加载首页、目录、借阅等读数据
        MW->>Pages: setSession / setManagementEnabled / 导航显隐
        MW->>MW: refreshLoans() + refreshNotifications()
        MW->>U: pages->setCurrentIndex(1) 显示主界面
    end
```

### 4.3 关键分支与细节

- **启动失败也要构造主窗口**：`main()` 始终把 `startup` 结果传给 `MainWindow`；连接失败时仍能显示登录页，但 `dataLoaded=false`，点击登录会提示“无法登录：数据库连接或数据加载失败……”，状态栏会显示具体原因。
- **启动失败的两种情形**：`container.initialize()` 失败（连库/迁移/设置）或 `readDataRevisions()` 失败；此时**不会**启动 `DatabaseRevisionWatcher` 线程。
- **同步线程**：`main()` 中 `watcher->moveToThread(&syncThread)`，启动后每 2 秒读取 `data_revisions`；`revisionsChanged` 连到 `MainWindow::syncRemoteChanges`，由它比较四个版本号并刷新受影响页面。窗口销毁前 `syncThread.quit()` / `wait()`。
- **重复登录**：`buildMainPage()` 第二次进入时不会重建所有页面，只重新创建首页（`mainPages[0]` 被替换），避免“登出再登录”后页面状态丢失。
- **登出**：`MainWindow::logout()` 写审计日志、`appContext.logout()`、清空登录输入框、`pages->setCurrentIndex(0)`；再次登录时重新按角色设置导航与页面会话。
- **导航**：12 个导航项（首页、我的图书馆、图书目录、图书管理、分类管理、借阅管理、读者管理、馆员管理、统计看板、系统设置、公告管理、操作日志）。读者只看到“我的图书馆”而非“借阅管理”；`登录` 后按角色隐藏无权限项。

---

## 5. 业务学习路线

### 5.1 路线总览

```mermaid
flowchart LR
    S0["0 跑起来<br/>README / CMake / sql"] --> S1["1 公共与领域<br/>common/* domain/*"]
    S1 --> S2["2 启动装配<br/>main.cpp / ApplicationServices"]
    S2 --> S3["3 登录授权<br/>AuthApplicationService / LoginPage / login()"]
    S3 --> S4["4 图书分类<br/>BookApplicationService / BookPage / KindPage"]
    S4 --> S5["5 借阅预约<br/>LoanApplicationService / BorrowPage"]
    S5 --> S6["6 用户账号<br/>UserApplicationService / MySqlUserRepository"]
    S6 --> S7["7 统计运营<br/>Statistics / Settings / Notice / Audit / Dashboard / Notification"]
    S7 --> S8["8 同步与一致性<br/>DataRevisions / DatabaseRevisionWatcher / 事务"]
    S8 --> S9["9 测试与扩展<br/>tests/support / collaboration"]
```

### 5.2 分站阅读

#### 第 0 站：先跑起来（约 15 分钟）

读：`README.md`、`CMakeLists.txt`、`sql/library_mvp.sql`、`scripts/run_library.ps1`。

要搞清楚的事：

- 项目依赖 Qt（Core / Widgets / Sql / Test）与 MySQL，C++17；
- 数据库名 `library_mvp`，连接参数由首次运行向导采集并保存在用户配置目录（`database.ini`），无配置时兼容 `LIBRARY_DB_*` 环境变量；
- 有 13 个测试目标，默认使用内存仓储，不需要 MySQL 也能跑。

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

读：`src/main.cpp` → `src/infrastructure/ApplicationServices.h/.cpp` → `MySqlConnection.*` → `MigrationManager.*` → `DatabaseRevisionWatcher.*`；再对照第 4 节的启动图。

要搞清楚的事：

- `ApplicationServices` 的成员初始化顺序：先仓储、再服务，谁依赖谁；
- `initialize()` 的三步：开连接 → 迁移 → 重载设置；
- 为什么 `main()` 拿到 `ServiceRegistry` 而不是 `ApplicationServices`；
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

读：`src/application/LoanApplicationService.h/.cpp` → `ports` 中的 `ILoanRepository`/`IReservationRepository` → `MySqlLoanRepository.*` → `BorrowPage.*` → `tests/team2_circulation/`。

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
- 统计员能看什么、不能看什么；
- 操作日志的写入触发点（`MainWindow::audit()`、借阅页 `auditRequested`）。

#### 第 8 站：多端同步与一致性（约 30 分钟）

读：`src/common/DataRevisions.h` → `src/infrastructure/mysql/DataRevisionReader.h`、`DataRevisions.*`、`DatabaseRevisionWatcher.*` → `MySqlRepositoryBase.*` 中的 `lockCoreRevision()` / `incrementRevision()` → `mainwindow.cpp` 的 `syncRemoteChanges()` → `docs/architecture.md` 4.6 节。

关注：

- 四个版本号分别代表什么；哪些写操作递增哪个版本；
- 接收端如何避免“版本没变也刷新”；
- 为什么用独立线程与独立连接轮询；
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
| 改借阅规则 | `LoanApplicationService.cpp` 的 `borrowBook` / `returnBook` / `renewBook` | `MySqlLoanRepository.cpp`、`BorrowPage.cpp`、`team2_circulation/` |
| 改页面样式 | 对应 `pages/*.cpp`、`mainwindow.cpp` 样式表 | `presentationstyle.h`、`mainwindow_ui.h` |
| 改数据库结构 | `sql/library_mvp.sql`、`MigrationManager.cpp` | 对应 `MySql*Repository.cpp`、`docs/database.md` |
| 加一个应用服务 | `application/ports/Repositories.h`、`application/ApplicationServices.h`、`application/contracts/PresentationContracts.h` | `infrastructure/ApplicationServices.cpp`、`RemoteServiceRegistry.*`、`ServiceRegistry`、`MainWindow` |
| 排查数据不刷新 | `mainwindow.cpp` 的 `refreshLoadedData` / `syncRemoteChanges` | `DatabaseRevisionWatcher.cpp`、`DataRevisions` |
| 修某条业务规则 | 对应 `*ApplicationService.cpp` | 它依赖的端口、以及对应 `tests/` 用例 |

### 5.4 读源码的三个方法

1. **顺着一次调用走到底**：任选一个按钮（例如“借书”），从页面槽函数 → 应用服务 → 端口 → 仓储 → SQL，画出自己的调用链，再和第 2、3 节的图对照。
2. **把测试当规格说明**：`tests/` 里的每个用例名基本就是业务规则的一句话描述，先读用例再看实现，比逐行读实现快。
3. **先看接口再看实现**：`application/contracts/ServiceContracts.h` 和 `ports/Repositories.h` 定义了系统“能做什么”，实现细节可以按需再翻。

### 5.5 自测练习（可选）

1. 不看代码，说出 `MainWindow::login()` 里做了哪 6 件事；
2. 找到“读者只能给自己借书”是在哪一层、哪个函数强制执行的；
3. 找出“借书成功后库存减 1”发生在哪条 SQL 语句里，以及它如何与事务/版本号配合；
4. 给 `BookQuery` 增加一个 `author` 筛选条件，需要改哪些文件？（提示：端口签名、仓储 SQL、页面控件、测试）
5. 用 `InMemoryStore` 写一个“分类停用后不能新增图书”的测试，需要构造哪些数据？

### 5.6 术语表

| 术语 | 含义 |
|---|---|
| `Session` | 一次登录的会话：用户编号、账号、显示名、角色 |
| `WorkerRole` | 读者 / 馆员 / 管理员 / 统计员 |
| `Book` / `Kind` | 图书 / 分类（`books`、`kinds` 表） |
| `Loan` / `Reservation` | 借阅记录 / 预约（`loans`、`reservations` 表） |
| `Reader` / `Worker` | 读者 / 馆员账号（共享 `users` 表） |
| `OperationResult` | 写操作结果，带错误码 |
| `QueryResult<T>` | 读操作结果，带 `items`、`totalItems`、分页信息 |
| `I*Repository` | 仓储端口，应用层调用、基础设施实现 |
| `ServiceRegistry` | 10 个 `I*Facade` 服务契约的引用集合，由组合根注入主窗口，本地装配与远程装配共用 |
| `data_revisions` | 四个数据域的版本号表，用于多客户端同步 |
| `InMemoryStore` | 测试用内存仓储，实现全部端口 |
