# 项目架构说明

系统用 C++17、Qt Widgets 和 MySQL 实现。**网络版由客户端和服务端组成，单机版在桌面进程内完成同一套业务。** 两者共用页面、应用服务代码和数据库结构。

[总体架构图](#2-总体架构图) · [构建依赖](#31-构建依赖图) · [数据库](./database.md) · [业务模块](./modules.md) · [网络部署与联调](./network.md)

## 1. 架构目标

页面通过统一的服务接口发起操作，应用服务执行授权和业务规则，仓储负责事务与并发控制。切换运行模式时，变化的是服务调用方式和数据库连接所在的进程。

| 运行角色 | CMake 目标与入口 | 职责 | 连接 MySQL |
|---|---|---|---|
| Client | [LibraryClient](../src/network/client_main.cpp) | Qt 界面、远程服务代理、版本轮询 | 否 |
| Server | [LibraryServer](../src/server/main.cpp) | HTTP 接口、会话校验、应用服务、持久化 | 是 |
| Standalone | [BooksManagementSystem](../src/main.cpp) | 默认在同一进程运行 Qt 界面和本地服务 | 默认连接 |

兼容入口 `BooksManagementSystem` 传入 `--mode remote` 或 `--server <URL>` 时走 Client 路径，跳过本地数据库配置与初始化。

## 2. 总体架构图

**从下往上看分层**，MySQL 保存数据，Infra 实现仓储，Domain 提供业务模型，Service 组织用例，最上方是三个程序入口。**沿箭头往下看调用**，左侧跨进程，右侧在同一进程内完成。

```mermaid
flowchart TB
    subgraph Net["网络模式"]
        Client["<b>LibraryClient · 客户端</b><br/>Qt 界面<br/>RemoteServiceRegistry"]
        Server["<b>LibraryServer · 服务端</b><br/>路由 · 会话校验 · 请求去重"]
        Client -->|HTTP + JSON| Server
    end

    subgraph Local["单机模式"]
        Desktop["<b>BooksManagementSystem</b><br/>Qt 界面<br/>本地 ServiceRegistry"]
        Standalone["<b>Standalone · 本地装配</b><br/>ApplicationServices"]
        Desktop -->|本地方法调用| Standalone
    end

    Server --> Service
    Standalone --> Service
    Service["<b>应用服务 · Service</b><br/>认证 · 馆藏 · 借阅 · 运营"]
    Service --> Domain["<b>领域 · Domain</b><br/>实体 · 密码策略"]
    Service --> Ports["<b>仓储接口 · Ports</b><br/>读写契约"]
    Service --> Common["<b>公共类型 · Common</b><br/>会话 · 查询 · 结果"]
    Ports --> Infra["<b>基础设施 · Infra</b><br/>MySQL 仓储 · 事务 · 迁移"]
    Infra --> DB[("<b>MySQL</b><br/>业务表 · data_revisions")]

    classDef entry fill:#eaf3ff,stroke:#3571ad,color:#123858
    classDef local fill:#ecf8f2,stroke:#25836c,color:#115541
    classDef service fill:#233f61,stroke:#233f61,color:#ffffff
    classDef model fill:#f4f0ff,stroke:#8365ad,color:#422a66
    classDef store fill:#fff5de,stroke:#bc8026,color:#694111
    class Client,Server entry
    class Desktop,Standalone local
    class Service service
    class Ports,Domain,Common model
    class Infra,DB store
    style Net fill:#f7faff,stroke:#aac4e1,color:#123858
    style Local fill:#f7fcf9,stroke:#a2cdbc,color:#115541
```

[查看高清 PNG](./architecture.png) · [表结构与版本号](./database.md)

- **网络路径**。多个 Client 各自持有会话令牌，通过 `/api/v1` 访问 Server。数据库连接参数仅提供给 Server。目录分页和版本查询在服务端完成鉴权后，分别直接调用目录仓储和版本读取函数。
- **单机路径**。界面直接调用本地服务。图中“单机模式”内的两个方框都在 `BooksManagementSystem` 内，启动时无需 Server。
- **共用部分**。下半图表示复用的代码和表结构。Server 和 Standalone 各自创建服务、仓储和数据库连接。应用服务使用领域对象和公共类型，通过仓储接口调用实际的 MySQL 实现。

## 3. 分层目录与构建目标

### 3.1 构建依赖图

箭头从可执行程序指向它**直接链接的项目库**。下表展开库之间的依赖，完整声明见 [CMakeLists.txt](../CMakeLists.txt)。

```mermaid
flowchart TB
    C["LibraryClient"] --> U["library_ui"]
    B["BooksManagementSystem"] --> U
    B --> Core["library_core"]
    S["LibraryServer"] --> N["library_network"]
    S --> I["library_infrastructure"]
    classDef exe fill:#233f61,stroke:#233f61,color:#fff
    classDef lib fill:#eaf3ff,stroke:#3571ad,color:#123858
    class C,B,S exe
    class U,Core,N,I lib
```

| 项目库 | 主要源码与职责 | 直接依赖 |
|---|---|---|
| `library_domain` | [领域对象与密码策略](../src/domain/)、[LoanView.cpp](../src/application/contracts/LoanView.cpp) | Qt Core |
| `library_application` | [应用服务](../src/application/)，通过接口访问仓储 | `library_domain`、Qt Core |
| `library_infrastructure` | [连接、迁移、仓储与本地装配](../src/infrastructure/) | `library_application`、Qt Sql，Windows 另需 crypt32 |
| `library_network` | [JSON 编解码](../src/network/Json.cpp)、[远程服务代理](../src/infrastructure/remote/) | Qt Network |
| `library_presentation_widgets` | [通用控件](../src/presentation/widgets/)和样式 | Qt Widgets |
| `library_ui` | [主窗口与页面](../src/presentation/)、[远程启动逻辑](../src/network/ClientStartup.cpp) | `library_presentation_widgets`、`library_network`、`library_domain` |
| `library_core` | 单机程序和测试使用的 INTERFACE 聚合目标 | 上述库中除 `library_ui` 外的五个库、Qt Widgets、Qt Sql |

`LibraryClient` 的运行包无需 Qt SQL 或 QMYSQL。`LibraryServer` 用 cpp-httplib 监听 HTTP，在 Windows 上另链接 ws2_32。配置整个工程时仍需安装 [构建说明](./network.md#6-从源码构建和测试) 中的 Qt 模块。

### 3.2 源码结构

| 要追踪的问题 | 推荐阅读顺序 |
|---|---|
| 页面如何调用服务 | [MainWindow](../src/presentation/mainwindow/mainwindow.cpp) → [ServiceRegistry](../src/application/ApplicationServices.h) → [表现层接口](../src/application/contracts/PresentationContracts.h) |
| 网络请求如何落到业务 | [RemoteServiceRegistry](../src/infrastructure/remote/RemoteServiceRegistry.cpp) → [API 路由](../src/server/Api.cpp) → [应用服务](../src/application/) |
| 业务如何读写数据 | [仓储接口](../src/application/ports/Repositories.h) → [MySQL 实现](../src/infrastructure/repositories/) → [表与索引](./database.md) |
| 如何替换依赖做测试 | [公共结果类型](../src/common/) → [测试替身与用例](../tests/) → [网络集成测试](../tests/network/integration.py) |

### 3.3 依赖规则

- 业务页面依赖 `I*Facade` 和读模型。数据库配置对话框只编入单机入口。
- 应用层定义仓储接口，基础设施层实现接口并注入服务。因此运行时由服务调用仓储，编译时由基础设施依赖应用层。
- `src/infrastructure/remote/` 编入 `library_network`。目录位置和构建边界需要结合上表理解。

## 4. 关键架构机制

### 4.1 组合根与依赖注入

[ServiceRegistry](../src/application/ApplicationServices.h) 包含十个服务接口引用和一个可选的 `IRemoteSession *remote`。`MainWindow` 按值保存注册表，服务实例由装配方持有，生命周期覆盖窗口。

| 入口 | 初始化和生命周期 |
|---|---|
| Standalone | 读取本地连接配置，必要时打开配置向导。[ApplicationServices](../src/infrastructure/ApplicationServices.cpp) 打开连接、迁移、加载设置，再读取初始版本并启动后台监听。 |
| Server | 从环境变量读取数据库配置，启动时先初始化和迁移。处理请求时，每个工作线程持有独立的 `ApplicationServices` 与 Qt SQL 连接。 |
| Client | `runRemoteClient()` 解析服务地址，创建 `RemoteServiceRegistry` 并把注册表交给窗口。远程会话接口提供异步登录、目录、封面等能力。 |

### 4.2 统一授权

`AuthApplicationService` 通过 `IAuthorizationService` 提供以下权限判断。

| 能力 | 允许角色 | 典型用途 |
|---|---|---|
| `canManageBooks` | 仅馆员 | 图书与分类写操作 |
| `canManageReaders` | 仅馆员 | 读者账号新增、编辑、启停、黑名单、重置密码 |
| `canManageWorkers` | 管理员（含初始超级管理员） | 人员管理页面、系统设置、公告维护、清空操作日志 |
| `canManageAdministrators` | 仅初始超级管理员 | 管理管理员账号、分配管理员角色 |
| `canManageWorker` | 管理员；目标为管理员时仅初始超级管理员 | 普通管理员只可维护馆员账号 |
| `canAssignWorkerRole` | 馆员角色由管理员分配；管理员角色仅初始超级管理员可分配 | 新增/编辑人员时的角色边界 |
| `canViewStatistics` | 馆员、管理员 | 统计看板与统计查询 |
| `canActForReader` | 读者本人；或馆员 | 借阅、归还、续借、预约与取消预约的数据归属 |

本地模式在桌面进程中校验 `Session`。网络模式下，[服务端](../src/server/Api.cpp) 根据令牌恢复身份，检查账号状态和角色，再限制可查询或操作的对象。读者只能办理本人业务。服务接口允许馆员代办，当前桌面端的馆员借阅管理页提供记录查询和到期提醒。管理员负责人员和系统运营。界面隐藏按钮只改善交互。

初始超级管理员仍属于 `Administrator`，由 `isSuperAdmin` 标记。普通管理员只能管理馆员，初始超级管理员可以管理其他管理员。不能停用当前登录账号，也不能降级或停用初始超级管理员。旧库中的统计员在迁移时转为馆员。

### 4.3 写结果与读结果

```mermaid
flowchart TB
    W["写操作<br/>OperationResult"] --> OK{"ok"}
    R["列表查询<br/>QueryResult"] --> OK
    OK -->|成功| Data["更新页面或展示数据"]
    OK -->|失败| Error["根据错误码提示原因"]
    classDef success fill:#ecf8f2,stroke:#25836c,color:#115541
    classDef failure fill:#fff2ed,stroke:#bc5938,color:#802c13
    class Data success
    class Error failure
```

`OperationResult` 携带 `ok`、`code` 和 `message`。`QueryResult<T>` 还提供 `items`、`totalItems`、`request` 与 `totalPages()`。需要全量数据时，`loadAllPages` 逐页读取并传播任一页的失败。只有查询成功且结果为空，页面才应显示“暂无数据”。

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

以两位读者争借最后一册为例。图中展示单次请求的两种结果，后进入事务的请求会看到最新库存。单机版从借阅服务开始读，省去 HTTP 和令牌校验。

```mermaid
sequenceDiagram
    participant C as 客户端
    participant A as 服务端 API
    participant S as 借阅服务
    participant R as 仓储与 MySQL
    C->>A: POST /loans/borrow
    A->>S: 传入已验证身份
    S->>R: 授权后申请借出
    R->>R: 加锁并复核库存
    alt 已无可借库存
        R-->>S: 回滚
        S-->>A: Conflict
        A-->>C: 409 刷新库存
    else 满足借阅条件
        R->>R: 写借阅和版本
        R-->>S: 提交成功
        S-->>A: 成功
        A-->>C: 记录审计，返回成功
    end
```

- [借阅服务](../src/application/LoanApplicationService.cpp) 使用 `canActForReader` 判断是否可为目标读者办理。服务端对无效会话返回 `401`，对越权请求返回 `403`。
- [借阅与预约仓储](../src/infrastructure/repositories/MySqlLoanRepository.cpp) 在事务内锁定 `core` 版本行及相关业务行，复核账号、库存、重复借阅与预约顺序。借出时扣减库存、写入借阅记录并更新版本，任一步失败都回滚。
- 服务端在业务成功后追加审计。审计失败不会回滚已提交的借阅。相同会话使用同一 `Idempotency-Key` 重试相同业务写请求，可以在十分钟内取回已成功的结果。

### 4.6 多客户端版本同步

写入方在同一事务中修改业务数据和 `data_revisions`，提交后其他连接才能看到新版本。两条读取路径最终都由 `MainWindow` 比较各个版本。

```mermaid
flowchart TB
    DB[("MySQL · data_revisions")]
    DB --> Local["单机后台线程<br/>DatabaseRevisionWatcher"]
    DB --> API["服务端<br/>GET /revisions"]
    API --> Client["客户端定时器<br/>异步接收版本"]
    Local -->|Qt 信号| Compare["主窗口逐项比较版本"]
    Client --> Compare
    Compare --> Refresh["刷新发生变化的内容"]
    classDef local fill:#ecf8f2,stroke:#25836c,color:#115541
    classDef net fill:#eaf3ff,stroke:#3571ad,color:#123858
    classDef store fill:#fff5de,stroke:#bc8026,color:#694111
    class Local local
    class API,Client net
    class DB store
```

| 版本 | 变化后刷新范围 |
|---|---|
| `core` | 馆藏、工作台、通知和当前业务页面 |
| `settings` | 系统设置缓存及相关界面 |
| `notices` | 通知中心和当前打开的公告页 |
| `audit` | 管理员当前打开的操作日志页。服务端对其他角色返回版本 0 |

同一次轮询可能命中多项。单机版的 [后台线程](../src/infrastructure/mysql/DatabaseRevisionWatcher.cpp) 使用独立连接。网络版在[登录后轮询](../src/network/ClientStartup.cpp)，正常间隔约两秒，失败时逐步延长至最多三十秒。轮询返回 `401` 时清除会话并回到登录流程。

### 4.7 表现层服务契约与本地/远程装配

[PresentationContracts.h](../src/application/contracts/PresentationContracts.h) 定义页面使用的服务接口，[PresentationTypes.h](../src/application/contracts/PresentationTypes.h) 定义查询条件和读模型。增加新能力时，同时检查具体应用服务、远程代理、JSON 编解码和 API 路由。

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

- **部署与信任**。单机版需要可信桌面和数据库凭据。网络版默认监听 `127.0.0.1:8080`，HTTP 明文传输口令、令牌和数据，仅适合受控内网。会话和请求去重记录随服务进程重启失效。
- **并发与同步**。单个服务进程支持并发读，登录和写入串行执行。跨进程一致性依靠 MySQL 事务和行锁。直接改表若未递增版本，其他窗口无法通过轮询感知变化。
- **响应与分页**。登录、目录、封面和轮询使用异步请求，部分页面仍同步等待。网络目录分页获取元数据并按需加载封面。图书和馆员管理页暂时仅显示前 100 条。
- **数据边界**。领域对象沿用 Qt 值类型，部分账号对象携带盐和密码哈希。服务端序列化时排除这些字段。

## 7. 新增功能的架构检查清单

- 是否明确属于哪个业务域？规则是否放在应用服务而非页面？
- 写操作是否接收 `Session` 并在入口完成授权？是否返回稳定 `ErrorCode`？
- 读操作是否返回 `QueryResult<T>`？失败是否会向页面传播？
- 新仓储能力是否先扩展 `application/ports/Repositories.h`？MySQL 与测试仓储是否都实现？
- 依赖是否通过构造函数注入，并更新 `ApplicationServices` / `ServiceRegistry`？
- 新增表现层用例是否先扩展 `contracts/PresentationContracts.h`，并在本地装配与 `RemoteServiceRegistry` 两侧同步实现？
- 是否在 `CMakeLists.txt` 对应层目标添加了源文件/头文件？
- 是否覆盖服务端身份校验、读写权限、对象归属、审计和版本递增？
- 是否为主流程、权限拒绝、错误传播和分页边界补充测试？
- 是否同步更新本文、[modules.md](./modules.md) 或 [database.md](./database.md)？
