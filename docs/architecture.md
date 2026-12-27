# 项目架构说明

本文是系统的架构设计主文档，说明分层边界、依赖方向、构建目标、关键运行时机制和架构限制。文档中的图使用 Mermaid 编写，VS Code、GitHub 及支持 Mermaid 的 Markdown 预览器可直接渲染。

相关文档：[数据库与持久化](./database.md)、[业务模块说明](./modules.md)、[开发与协作指南](./collaboration.md)。

## 1. 架构目标

系统是一个 **C++17 + Qt Widgets + MySQL** 的桌面应用，支持本地模式和[网络模式](./network.md)，架构目标如下：

1. **业务规则不散落在界面**：页面负责展示与交互，授权、借阅、通知、首页聚合和统计规则位于应用服务。
2. **依赖方向清晰**：应用层定义服务和仓储端口，基础设施实现端口；表现层不直接依赖 MySQL 或仓储实现。
3. **错误与分页显式化**：写操作返回 `OperationResult`，读操作返回 `QueryResult<T>`，调用方必须处理失败，不再把失败伪装成空列表或全零统计。
4. **数据访问可替换**：应用服务与测试共享仓储接口；生产使用 MySQL 仓储，默认测试使用 `InMemoryStore` / `FaultyStore`。
5. **多客户端一致性**：写操作使用事务和版本号，客户端通过版本轮询刷新受影响页面。

## 2. 总体架构图

```mermaid
flowchart TB
    subgraph Entry["启动与装配：src/main.cpp"]
        Main["main()"]
        SyncThread["QThread + DatabaseRevisionWatcher"]
    end

    subgraph Presentation["presentation：Qt 表现层"]
        Window["MainWindow<br/>导航、页面编排、事件转发"]
        Pages["Pages / Widgets / Style<br/>登录、首页、图书、借阅、用户、统计等"]
    end

    subgraph Application["application：应用层"]
        Registry["ServiceRegistry<br/>I*Facade 服务契约引用集合"]
        Services["Application Services<br/>Book / Loan / Auth / User / Statistics /<br/>Settings / Notice / Audit / Dashboard / Notification"]
        AuthPort["IAuthorizationService / requirePermission"]
        Contracts["contracts + dto<br/>PresentationContracts / ServiceContracts、Snapshot、记录、统计模型"]
        Ports["ports/Repositories.h<br/>仓储纯虚接口"]
    end

    subgraph Domain["domain：领域层"]
        Models["Book / Kind / Loan / Reservation /<br/>Reader / Worker / WorkerRole"]
        Security["AccountSecurity<br/>PBKDF2-HMAC-SHA256"]
    end

    subgraph Common["common：公共基础"]
        CommonTypes["ErrorCode / OperationResult / QueryResult<br/>PageRequest / PageResult / Session / DataRevisions"]
    end

    subgraph Infrastructure["infrastructure：基础设施层"]
        Composition["ApplicationServices<br/>组合根：连接、仓储、服务"]
        Remote["RemoteServiceRegistry<br/>Qt Network 远程代理"]
        MySQLInfra["MySqlConnection / MigrationManager /<br/>DataRevisions / DatabaseTransaction"]
        Repos["MySql*Repository<br/>Book / Loan / User / Authentication / System"]
    end

    DB[("MySQL<br/>library_mvp")]

    Main -->|"构造并 initialize()"| Composition
    Main -->|"读取初始版本"| MySQLInfra
    Main -->|"注入 registry + 启动结果"| Window
    Main -->|"启动/停止轮询线程"| SyncThread
    SyncThread -->|"revisionsChanged / errorOccurred / recovered 信号"| Window

    Window --> Pages
    Window -->|"登录会话 / 业务调用"| Services
    Pages -->|"调用服务 + Session 操作者"| Services
    Registry -.->|"暴露服务契约"| Services
    Remote -.->|"实现同一组契约"| Registry

    Remote -->|"HTTPS + JSON"| API["LibraryServer"]
    API -->|"服务端身份校验"| Services
    Services -->|"授权检查"| AuthPort
    Services -->|"读写端口"| Ports
    Services --> Contracts
    Services --> Models
    Services --> Security
    Services --> CommonTypes

    Repos -.->|"实现端口"| Ports
    Repos --> Models
    Repos --> CommonTypes
    Repos --> MySQLInfra
    MySQLInfra --> DB

    Window --> CommonTypes
    Pages --> CommonTypes
    CommonTypes -.->|"Session 使用 WorkerRole"| Models
```

### 图 2-1 解读

| 区域 | 职责 | 关键约束 |
|---|---|---|
| 启动与装配 | `main.cpp` 创建 `Infrastructure::ApplicationServices`，完成数据库初始化、版本读取，并启动版本轮询线程 | 只有 `main.cpp` 同时看到基础设施与表现层；它不实现业务规则 |
| 表现层 | `MainWindow` 管理导航和页面生命周期；页面负责渲染、校验输入格式、收集用户意图、显示服务返回结果 | 不包含 SQL；不包含授权、借阅、通知或首页统计规则；不包含 `infrastructure/` 头文件 |
| 应用层 | 编排用例、校验业务规则、强制授权、计算读模型、调用仓储端口并传播错误 | 只依赖领域、公共类型和自己的端口/契约，不反向依赖基础设施 |
| 领域层 | 领域数据结构、预约状态、角色枚举和密码安全策略 | 当前仍使用 Qt 值类型（`QString`、`QDate` 等） |
| 公共基础 | 错误码、结果类型、分页、会话、应用上下文、数据版本 DTO | `Session` 为了角色枚举引用 `domain/User.h`，因此 `common` 不是完全无领域依赖的独立内核 |
| 基础设施层 | MySQL 连接、迁移、事务、版本读取、仓储实现、依赖装配 | 实现应用层端口；仓储不直接操作 Qt 页面 |

> 图中虚线表示“实现、引用或类型依赖”，实线表示运行时调用/事件流；这只是阅读约定，不代表虚线的耦合更弱。

## 3. 分层目录与构建目标

### 3.1 构建依赖图

```mermaid
flowchart LR
    Domain["library_domain<br/>domain/AccountSecurity.cpp"]
    Application["library_application<br/>10 个应用服务"]
    Infrastructure["library_infrastructure<br/>MySQL、仓储、组合根、版本监视器"]
    Core["library_core（INTERFACE）<br/>聚合链接依赖"]
    AppTarget["BooksManagementSystem<br/>main.cpp + presentation/"]
    Tests["13 个测试目标<br/>Qt Test + InMemoryStore / FaultyStore"]

    Client["LibraryClient"] --> UI["library_ui"]
    UI --> Network["library_network"]
    Server["LibraryServer"] --> Network
    Server --> Infrastructure
    AppTarget --> UI
    AppTarget -->|"链接"| Core
    Tests -->|"链接"| Core
    Core -->|"聚合"| Infrastructure
    Core -->|"聚合"| Application
    Core -->|"聚合"| Domain
    Infrastructure -->|"依赖应用端口"| Application
    Application -->|"依赖领域"| Domain
```

> 箭头表示“依赖方向”：左侧目标依赖右侧目标。`library_core` 只是接口聚合，不存在独立编译产物；`library_application` 不链接 `library_infrastructure`。

| CMake 目标 | 源文件范围 | 依赖 | 说明 |
|---|---|---|---|
| `library_domain` | `src/domain/AccountSecurity.cpp` | Qt Core | 领域密码安全实现 |
| `library_application` | `src/application/*.cpp` | `library_domain`、Qt Core | 纯应用逻辑，可通过内存仓储独立测试 |
| `library_infrastructure` | `src/infrastructure/mysql/*.cpp`、`repositories/*.cpp`、`ApplicationServices.cpp` | `library_application`、Qt Sql | MySQL 适配器、迁移、轮询基础设施、组合根 |
| `library_network` | JSON、远程代理 | Qt Network | 网络通信 |
| `LibraryClient` | `src/network/client_main.cpp` | library_ui | 无 SQL 依赖的桌面客户端 |
| `LibraryServer` | `src/server/*.cpp` | library_infrastructure、library_network、cpp-httplib | 独立后端 |
| `library_core` | `INTERFACE` 接口库 | 三层库、Qt Widgets/Sql | 供可执行程序和测试链接的聚合入口 |
| `BooksManagementSystem` | `src/main.cpp`、`src/presentation/**` | `library_core`、Qt Widgets/Sql | 桌面应用 |
| 测试目标 | `tests/**` | `library_core`、Qt Test | 默认 13 个；MySQL 集成测试按选项追加 |

### 3.2 源码结构

```text
src/
├── main.cpp                         # 组合根入口、版本轮询线程生命周期
├── common/                          # 框架无关（除 Session 角色外）的公共契约
│   ├── ErrorCode.h / OperationResult.h
│   ├── Pagination.h / QueryResult.h
│   ├── Session.h / ApplicationContext.h
│   └── DataRevisions.h
├── domain/
│   ├── Book.h                       # Book、Kind
│   ├── Loan.h                       # Loan、Reservation、ReservationState
│   ├── User.h                       # Reader、Worker、WorkerRole
│   └── AccountSecurity.h/.cpp
├── application/
│   ├── AuthApplicationService.*     # 登录、密码确认、授权策略
│   ├── BookApplicationService.*     # 图书与分类
│   ├── LoanApplicationService.*     # 借阅、归还、续借、预约、筛选、概览
│   ├── UserApplicationService.*     # 读者与馆员账号维护
│   ├── StatisticsApplicationService.*
│   ├── SettingsApplicationService.*
│   ├── NoticeApplicationService.*
│   ├── AuditApplicationService.*
│   ├── DashboardApplicationService.*
│   ├── NotificationApplicationService.*
│   ├── Authorization.h              # IAuthorizationService 与 requirePermission
│   ├── ApplicationServices.h        # ServiceRegistry（I*Facade 接口引用集合）
│   ├── contracts/PresentationContracts.h  # 表现层服务门面 I*Facade
│   ├── contracts/PresentationTypes.h      # 查询条件与读模型 DTO
│   ├── contracts/ServiceContracts.h       # 面向业务域的窄接口
│   ├── dto/                         # Snapshot、系统信息、统计、公告/日志记录
│   └── ports/Repositories.h
├── infrastructure/
│   ├── ApplicationServices.h/.cpp   # 本地装配组合根
│   ├── remote/RemoteServiceRegistry.*  # 网络代理与客户端令牌管理
│   ├── mysql/                       # 连接、迁移、事务、版本、监视器
│   └── repositories/                # MySql*Repository 与基类
└── presentation/
    ├── mainwindow/                  # 主窗口、认证/刷新拆分文件、.ui
    ├── pages/                       # 业务页面
    ├── widgets/                     # Qt 控件工厂
    └── style/                       # 页面样式
```

### 3.3 依赖规则

**允许的依赖方向：**

```text
presentation ──▶ application ──▶ domain
     │                 │
     └──────────────▶ common ◀── domain / infrastructure

infrastructure ──▶ application ports / dto ──▶ domain / common
main.cpp ──▶ infrastructure + presentation（仅装配）
```

**硬性约束：**

- `src/presentation/` 与 `src/application/` 不包含 `infrastructure/`、`<QSql*>` 或 SQL 语句。
- 应用服务只依赖 `application/ports/Repositories.h` 定义的接口，不依赖 `MySql*Repository` 具体类。
- 组合根 `ApplicationServices` 位于 `infrastructure`，负责创建并注入具体仓储、认证与设置服务。
- 表现层只依赖 `application/contracts/PresentationContracts.h` 中的 `I*Facade` 接口，不包含具体 `*ApplicationService` 头文件；页面与主窗口通过接口引用/指针调用服务。
- 新增应用服务依赖时，通过构造函数注入并更新 `ApplicationServices` 和 `ServiceRegistry`，不要在服务内部 `new` 具体实现。
- 新增持久化能力时，先扩展端口和应用用例，再实现 MySQL 仓储与测试仓储。

## 4. 关键架构机制

### 4.1 组合根与依赖注入

1. `main.cpp` 创建 `Library::Infrastructure::ApplicationServices`。
2. 调用 `initialize()`：打开 `MySqlConnection` → 执行 `MigrationManager::migrate()` → 重新加载系统设置。
3. 读取初始 `DataRevisions`；连接或迁移失败时不启动轮询线程。
4. 将 `Application::ServiceRegistry`、启动结果、初始版本和版本错误信息注入 `MainWindow`。
5. `MainWindow` 只保存 `ServiceRegistry` 的引用；它不再持有数据库连接、仓储或 `ApplicationServices`。`ServiceRegistry` 的 10 个成员都是 `I*Facade` 接口引用，本地装配与网络装配可以互换而不修改表现层代码。
6. `MainWindow` 在登录成功后把当前 `Session` 交给各页面；页面在写操作时把该 `Session` 作为显式操作者传给应用服务。

### 4.2 统一授权

`AuthApplicationService` 实现 `IAuthorizationService`：

| 能力 | 允许角色 | 典型用途 |
|---|---|---|
| `canManageBooks` | 仅馆员 | 图书/分类写操作、为读者办理借还/预约 |
| `canManageReaders` | 仅馆员 | 读者账号新增、编辑、启停、黑名单、重置密码 |
| `canManageWorkers` | 管理员（含初始超级管理员） | 人员管理页面、系统设置、公告维护、清空操作日志 |
| `canManageAdministrators` | 仅初始超级管理员 | 管理管理员账号、分配管理员角色 |
| `canManageWorker` | 管理员；目标为管理员时仅初始超级管理员 | 普通管理员只可维护馆员账号 |
| `canAssignWorkerRole` | 馆员角色由管理员分配；管理员角色仅初始超级管理员可分配 | 新增/编辑人员时的角色边界 |
| `canViewStatistics` | 馆员、管理员 | 统计看板与统计查询 |
| `canActForReader` | 读者本人；或馆员 | 借阅、归还、续借、预约与取消预约的数据归属 |

授权规则：

- 写操作在应用服务方法入口检查，未登录返回 `Unauthenticated`，已登录但无权限返回 `Forbidden`。
- 角色集合仅保留 `Reader`、`Librarian`、`Administrator`；原统计员角色已移除，旧库统计员账号在迁移时转为馆员。
- `Worker::isSuperAdmin` 与 `Session::isSuperAdmin` 标记初始超级管理员，其 `role` 仍为 `Administrator`，不新增独立角色；通过用户界面 CRUD 新建的任何管理员都不会自动获得该标记。
- 普通管理员不能新增、编辑、启停或重置其他管理员账号，也不能把馆员提升为管理员；只能管理馆员。初始超级管理员负责管理员账号管理，但不能被降级或停用。
- 管理员不具有图书、分类、读者、借阅和预约的办理权限；这些日常业务只由馆员办理，读者只办理本人业务。
- 读者修改本人密码、馆员修改本人密码允许自助；超级管理员可修改其他账号密码；普通管理员不能修改其他管理员密码。
- 不能停用当前登录账号，初始超级管理员不能降级或停用；这些规则位于 `UserApplicationService`。
- 读取授权状态由 `Session.authenticated`、`role` 与 `isSuperAdmin` 决定；导航项和按钮显隐是交互体验，不是安全边界。
- 本地模式在桌面进程中授权。网络模式由服务端令牌解析身份，管理类查询和写入都验证权限。

### 4.3 写结果与读结果

```mermaid
flowchart LR
    Page["页面 / 调用方"] -->|"写命令 + Session"| AppWrite["应用服务写方法"]
    AppWrite -->|"OperationResult<br/>ok / message / ErrorCode"| Page

    Page -->|"查询条件 / Session"| AppRead["应用服务读方法"]
    AppRead -->|"Repository PageResult / List"| Port["仓储端口"]
    Port -->|"数据或失败"| AppRead
    AppRead -->|"QueryResult<T><br/>ok / code / message / items / totalItems / request"| Page
    Page -->|"ok=true 渲染"| View["界面模型 / 表格"]
    Page -->|"ok=false 显示错误"| Error["状态栏 / 页面提示"]
```

- **`OperationResult`**：用于写操作和认证结果，携带 `ok`、`message`、`ErrorCode`。
- **`QueryResult<T>`**：用于列表/分页查询，携带 `ok`、`code`、`message`、`items`、`totalItems`、`request`，并提供 `totalPages()`。
- **`loadAllPages`**：按 `PageRequest::MaximumPageSize` 逐页加载全部结果；公告、日志、读者、馆员、预约、借阅全量视图使用该模式，任一页失败都会返回失败结果。
- **错误传播**：`BookApplicationService`、`LoanApplicationService`、`UserApplicationService`、`StatisticsApplicationService` 等从仓储结果转换为 `QueryResult` 失败；页面显示 `message`，不再把失败显示为“暂无数据”或全零统计。
- **MySQL 错误码**：借阅/预约仓储把读者不存在、库存不足、重复预约、并发冲突等映射为 `NotFound`、`Conflict`、`Validation`、`Forbidden`、`Unavailable`、`Persistence`。

### 4.4 应用层读模型与业务规则下沉

| 页面/需求 | 应用服务与输出 | 页面职责 |
|---|---|---|
| 首页工作台 | `DashboardApplicationService::load()` → `DashboardSnapshot`（馆藏汇总、今日借阅、读者数、热门分类、推荐图书） | 渲染指标卡、分类列表、推荐卡片 |
| 右上角通知中心 | `NotificationApplicationService::load()` → `NotificationSnapshot`（已发布公告、逾期提醒、七天内到期提醒） | 渲染公告/提醒菜单、角标和跳转 |
| 借阅列表筛选 | `LoanApplicationService::searchLoans(session, BorrowQuery)` → `QueryResult<LoanView>` | 根据查询状态展示表格，不再自行筛选“即将到期” |
| “我的图书馆”概览 | `LoanApplicationService::overview(session, readerId)` → `LoanOverview`（当前借阅、七天内到期、逾期、可借册数） | 显示四个概览数字 |
| 馆藏/统计 | `BookApplicationService::summary()`、`StatisticsApplicationService::summary/dailyBorrows/topBooks/topCategories` | 显示指标和图表 |
| 公告/日志/图书/用户写操作 | 对应应用服务的写方法 + `Session` | 收集表单、显示结果、刷新页面 |

`LoanApplicationService::searchLoans` 负责 `BorrowQuery.status` 的语义：`1` 借阅中、`2` 逾期、`3` 已归还、`4` 七天内到期；仅馆员可查看全部借阅明细，读者查询会自动限定为本人，管理员无权查询或办理借阅。

### 4.5 借阅与预约的分层调用

```mermaid
sequenceDiagram
    actor User as 用户
    participant Page as BorrowPage
    participant Auth as IAuthorizationService
    participant Loan as LoanApplicationService
    participant Port as ILoanRepository / IReservationRepository
    participant MySql as MySqlLoanRepository / MySqlReservationRepository
    participant DB as MySQL

    User->>Page: 读者在详情页提交借阅（馆员端不代办借还）
    Page->>Loan: borrowBook(session, readerId, bookId)
    Loan->>Auth: canActForReader(session, readerId)
    alt 未登录或越权
        Auth-->>Loan: false
        Loan-->>Page: OperationResult(Unauthenticated / Forbidden)
        Page-->>User: 显示错误，不刷新数据
    else 已授权
        Loan->>Port: borrow(readerId, bookId, date, loanDays, ...)
        Port->>MySql: 具体仓储实现
        MySql->>DB: 事务：锁定 core 版本、校验读者/图书/库存/预约
        MySql->>DB: 写借阅、扣库存、履约待取预约、递增版本并提交
        DB-->>MySql: 提交结果
        MySql-->>Loan: OperationResult
        Loan-->>Page: 成功消息
        Page->>Loan: 重新查询借阅列表 / 概览
        Loan-->>Page: QueryResult<LoanView> / QueryResult<LoanOverview>
        Page-->>User: 更新表格并发出 loansChanged
    end
```

### 4.6 多客户端版本同步

```mermaid
sequenceDiagram
    participant Main as main.cpp
    participant Watcher as DatabaseRevisionWatcher（独立 QThread）
    participant DB as MySQL data_revisions
    participant Window as MainWindow
    participant Services as ServiceRegistry 应用服务
    participant Pages as 相关页面

    Main->>Watcher: 创建并 moveToThread，启动 QThread
    loop 每 2 秒
        Watcher->>DB: SELECT domain, revision
        DB-->>Watcher: core / settings / notices / audit
        Watcher-->>Window: revisionsChanged(core, settings, notices, audit)
    end
    Window->>Window: 比较 observedRevisions 与 latest
    alt core 变化
        Window->>Services: 重新查询图书、借阅、读者、馆员、统计
        Services-->>Window: QueryResult
        Window->>Pages: 刷新目录、详情、管理、首页、借阅页
    else settings 变化
        Window->>Services: settingsService.reload()
        Services-->>Window: 更新设置缓存并刷新借阅/设置页
    else notices / audit 变化
        Window->>Services: noticeService.all() / auditService.entries()
        Window->>Pages: 刷新通知中心、公告页或日志页
    end
```

- 轮询线程由 `main.cpp` 管理生命周期；`MainWindow` 只接收 Qt 信号并更新界面。
- 写事务提交成功后递增对应域的版本号；应用服务不一定维护页面级业务缓存，列表/统计通常重新查询数据库以保持结果一致。
- 如果 `revisionsChanged` 对应的页面刷新查询失败，页面会显示应用服务返回的错误；同步线程自身错误通过 `errorOccurred` / `recovered` 转到状态栏提示。

### 4.7 表现层服务契约与本地/远程装配

`application/contracts/PresentationContracts.h` 定义 10 个 `I*Facade` 纯虚接口，覆盖页面与 `MainWindow` 实际调用的应用能力；查询条件与读模型 DTO 集中在 `PresentationTypes.h`（从 `*ApplicationService.h` 抽出，避免契约头与服务头循环包含）。接口方法签名与具体服务保持一致，具体服务类只在头文件追加继承即可实现契约，业务实现不变。

| 装配方式 | 提供者 | 现状 |
|---|---|---|
| 本地（默认） | `Infrastructure::ApplicationServices::registry()` | 具体服务向上转型为接口引用，`main.cpp` 使用 |
| 网络 | `Infrastructure::RemoteServiceRegistry::registry()` | 实现相同的服务接口，使用 HTTP/JSON、服务端会话和异步版本轮询 |

`presentation_contracts_test` 用 `static_assert` 校验注册表成员类型与具体服务的继承关系，并验证两套注册表都能构造完整 `ServiceRegistry`、无地址的远程调用会显式失败。`network_test` 和 `tests/network/integration.py` 验证编解码、远程调用、角色授权、跨客户端库存和会话失效。

## 5. 目录与模块映射

| 业务域 | 应用服务 | 主要页面 | 仓储实现 | 测试 |
|---|---|---|---|---|
| 图书与分类 | `BookApplicationService` | `BooksPage`、`BookDetailPage`、`BookPage`、`KindPage` | `MySqlBookRepository`、`MySqlKindRepository` | `team1_book_service_test`、`team1_books_test` |
| 借阅与预约 | `LoanApplicationService` | `BorrowPage` | `MySqlLoanRepository`、`MySqlReservationRepository` | `team2_circulation_test`、`team2_borrow_page_test` |
| 认证与用户 | `AuthApplicationService`、`UserApplicationService` | `LoginPage`、`ReaderManagementPage`、`WorkerManagementPage` | `MySqlAuthenticationRepository`、`MySqlUserRepository` | `authapplicationservice_test`、`team3_users_test` |
| 统计与系统运营 | `StatisticsApplicationService`、`SettingsApplicationService`、`NoticeApplicationService`、`AuditApplicationService` | `DashboardPage`、`StatisticsPage`、`SettingsPage`、`NoticesPage`、`AuditPage` | `MySqlStatisticsRepository`、`MySqlSettingsRepository`、`MySqlNoticeRepository`、`MySqlAuditRepository` | `team4_statistics_test`、`application_quality_test` |
| 首页与通知 | `DashboardApplicationService`、`NotificationApplicationService` | `DashboardPage`、`MainWindow` 通知菜单/角标 | 使用 `IStatisticsRepository`、`ILoanRepository`、`INoticeRepository`、`IBookRepository` | `application_quality_test`、`page_widgets_test` |
| 人员管理 | `UserApplicationService`、`AuthApplicationService` | `WorkerManagementPage`（图书管理页同款筛选/表格/详情/对话框模式） | `MySqlUserRepository`（`workers.is_super_admin`） | `team3_users_test`、`page_widgets_test` |
| 跨层契约 | `Application::ServiceRegistry`、`PresentationContracts.h` 的 `I*Facade`、`Application::IAuthorizationService` | `MainWindow`、各页面 | `Infrastructure::ApplicationServices`、`Infrastructure::RemoteServiceRegistry` | `presentation_contracts_test`、`application_contracts_test`、`application_quality_test` |

> 详细规则和维护边界见 [modules.md](./modules.md) 与 [collaboration.md](./collaboration.md)。

## 6. 架构边界与后续演进

当前实现有意保持轻量，以下是已知边界，避免文档与实际能力不一致：

1. **授权**。本地模式依赖可信桌面进程。网络模式的用户身份和权限由服务端确定。
2. **界面响应**。登录、目录、封面和轮询使用异步请求。部分旧页面仍等待服务返回，网络延迟会影响操作。
3. **领域模型使用 Qt 值类型**：`Book/Loan/Reader/Worker` 直接使用 Qt 类型，`Reader/Worker` 还携带密码盐/哈希字段；尚未拆分为纯领域实体与认证 DTO。
4. **分页**。网络目录按页查询，桌面端汇总元数据后筛选，封面按可见区域加载。图书和馆员管理页暂时只显示查询结果的前 100 条。
5. **读权限**。网络管理查询在服务端检查角色，读者借阅和预约按本人身份过滤。本地模式的部分只读列表仍依赖管理页面约定。
6. **多客户端同步是轮询而非推送**：依赖 `data_revisions` 递增；直接执行 SQL 或旧客户端不会递增版本。核心写事务通过版本行锁串行化，适合当前规模。
7. **集成验证**。默认测试无需 MySQL。使用 `tests/network/integration.py` 验证临时数据库中的并发借阅、预约、越权拒绝、令牌失效和 Qt 窗口联调。
8. **系统设置缓存**：`SettingsApplicationService` 缓存当前设置，跨客户端更新依赖版本同步或重新登录/刷新；其他列表和统计大多每次查询数据库。
9. **运行范围**。网络版面向受控内网，采用单实例、每个工作线程独立连接、内存会话和有时限的请求去重。详见[部署和验证说明](./network.md)。

## 7. 新增功能的架构检查清单

- 是否明确属于哪个业务域？规则是否放在应用服务而非页面？
- 写操作是否接收 `Session` 并在入口完成授权？是否返回稳定 `ErrorCode`？
- 读操作是否返回 `QueryResult<T>`？失败是否会向页面传播？
- 新仓储能力是否先扩展 `application/ports/Repositories.h`？MySQL 与测试仓储是否都实现？
- 依赖是否通过构造函数注入，并更新 `ApplicationServices` / `ServiceRegistry`？
- 新增表现层用例是否先扩展 `contracts/PresentationContracts.h`，并在本地装配与 `RemoteServiceRegistry` 两侧同步实现？
- 是否在 `CMakeLists.txt` 对应层目标添加了源文件/头文件？
- 是否为主流程、权限拒绝、错误传播和分页边界补充测试？
- 是否同步更新本文、[modules.md](./modules.md) 或 [database.md](./database.md)？
