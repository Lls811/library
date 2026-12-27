# 开发与协作指南

本文面向参与本项目的开发、测试和文档维护者，约定责任边界、接口变更、Git 流程、验证门槛和交接方式。架构图与分层规则见 [architecture.md](./architecture.md)，模块规则见 [modules.md](./modules.md)。

## 1. 协作原则

1. **代码与文档同源**：行为、接口、路径或数据库结构变化时，在同一个提交/PR 中更新对应文档，不把说明留在个人聊天记录里。
2. **先约定接口，再并行实现**：跨模块依赖先确定 DTO、服务契约、仓储端口和错误码，再各自实现，不在页面里临时拼业务逻辑。
3. **按业务域负责，按层实现**：每个业务域跨越应用服务、仓储、页面和测试；公共层（`common`、`domain`、`contracts`、`ApplicationServices`、`ServiceRegistry`、`CMakeLists.txt`、`main.cpp`、`MainWindow`）由架构/集成负责人把关。
4. **小步提交，显式失败**：每次提交只解决一个可验证问题；不要吞错误、返回全零/空列表冒充成功，也不要把失败静默成“暂无数据”。
5. **默认安全与一致**：不提交密码/密钥；数据库写入使用事务和版本递增；业务规则和授权校验位于应用服务入口。

## 2. 责任域与代码归属

下表按当前分层结构划分维护责任。历史任务中的“队员 1~4”仅对应测试目录名称，不代表可以绕过分层边界直接修改公共层。

| 责任域 | 核心职责 | 主要文件 | 对外协作接口 |
|---|---|---|---|
| 架构与集成 | 分层规则、公共契约、组合根、主窗口编排、构建/测试基础设施、发布集成 | `src/common/`、`src/domain/`、`src/application/contracts/`、`src/application/Authorization.h`、`src/application/ApplicationServices.h`、`src/infrastructure/ApplicationServices.*`、`src/infrastructure/remote/`、`src/network/`、`src/server/`、`src/presentation/mainwindow/`、`src/main.cpp`、`CMakeLists.txt` | 所有模块的公共接口、`PresentationContracts.h` 的 `I*Facade`、`ServiceRegistry`、构建目标 |
| 图书与分类 | 图书浏览/管理、分类维护、库存校验、下架/恢复、图书仓储与页面 | `BookApplicationService.*`、`MySqlBookRepository.*`、`presentation/pages/{bookspage,bookdetailpage,bookpage,kindpage}.*` | `IBookService`、`IKindService`、`BookQuery`、`StockSummary`、`Book/Kind` |
| 借阅与预约 | 借还续借、预约队列、逾期/罚金、借阅筛选/概览、借阅仓储与页面 | `LoanApplicationService.*`、`MySqlLoanRepository.*`、`presentation/pages/borrowpage.*` | `IBorrowService`、`ILoanRepository`、`IReservationRepository`、`BorrowQuery`、`LoanView`、`LoanOverview` |
| 认证与用户 | 登录、会话、授权策略、读者/馆员账号维护、密码安全、认证/用户仓储与页面 | `AuthApplicationService.*`、`UserApplicationService.*`、`AccountSecurity.*`、`MySqlUserRepository.*`、`MySqlAuthenticationRepository.*`、`presentation/pages/{loginpage,readermanagementpage,workermanagementpage}.*` | `IAuthorizationService`、`IUserService`、`IWorkerService`、`IReaderRepository`、`IUserRepository`、`Session` |
| 统计与系统运营 | 统计看板、系统设置、公告、操作日志、首页读模型、通知读模型及页面 | `Statistics/Settings/Notice/Audit/Dashboard/NotificationApplicationService.*`、`MySqlSystemRepository.*`、`presentation/pages/{dashboardpage,statisticspage,settingspage,noticespage,auditpage}.*` | `IStatisticsService`、`IInformationService`、`INoticeRepository`、`IAuditRepository`、`DashboardSnapshot`、`NotificationSnapshot` |
| 测试与质量 | 补全各域单元测试/页面测试、维护 `InMemoryStore`/`FaultyStore`、验证权限和错误传播、集成测试部署 | `tests/**`、`CMakeLists.txt` 中测试目标 | 测试夹具、错误注入、回归报告 |

### 2.1 修改边界

- **业务域负责人**可修改自己域的 application service、对应仓储实现、页面和测试；修改公共契约/端口或 `ApplicationServices` 前必须先与架构负责人确认影响面。
- **跨模块影响必须显式通知**：例如更改 `Repositories.h`、DTO 字段、`ErrorCode`、`Session`、`MainWindow` 信号会同时影响多个域；PR 描述中列出影响模块和迁移步骤。
- **不要直接编辑其他域的私有实现**来绕过接口；优先通过端口、服务契约或事件/信号协作。
- **历史路径不要恢复**：旧的 `include/`、`src/team*`、`LibraryDatabase` 和 `Library::Team*` 命名已移除；新增代码统一使用 `src/` 根包含路径和 `Library::Application` / `Library::Presentation` 等现行命名空间。

## 3. 接口与变更流程

### 3.1 新增一个用例

1. 在对应域明确输入、输出和失败场景，必要时在 `src/application/dto/` 增加 DTO/Snapshot。
2. 如需新的持久化能力，先扩展 `src/application/ports/Repositories.h`，同时实现 MySQL 仓储与 `tests/support/inmemorystore.h`（以及需要错误注入时的 `FaultyStore`）。
3. 在 Application Service 实现用例：先授权/校验，再调用端口，返回 `OperationResult`（写）或 `QueryResult<T>`（读）。
4. 在 `src/infrastructure/ApplicationServices.*` 装配新依赖，并更新 `src/application/ApplicationServices.h` 的 `ServiceRegistry`（如果页面需要访问）；若新增表现层调用，须先扩展 `contracts/PresentationContracts.h` 的 `I*Facade` 并同步 `RemoteServiceRegistry` 远程实现。
5. 页面通过注册的服务引用调用，传入 `Session`，正确显示 `message` 和错误状态；不把业务规则复制到 Qt slot。
6. 在 `CMakeLists.txt` 对应层目标添加新源文件，补服务层测试和必要的页面测试，更新 [modules.md](./modules.md) / [architecture.md](./architecture.md)。

### 3.2 接口契约约定

- 写方法签名必须包含 `const Session &actor`（认证/登录方法除外），并返回 `OperationResult`；不要静默返回 `void`。
- 读方法返回 `QueryResult<T>`；分页方法接受 `PageRequest` 并填充 `totalItems/request`；全量读取使用 `loadAllPages`，不要手工写 `break` 后返回空列表。
- 新增错误码前先检查 `src/common/ErrorCode.h` 是否已有合适语义；保持 `Validation`、`NotFound`、`Conflict`、`Unauthenticated`、`Forbidden`、`Unavailable`、`Persistence` 的稳定含义。
- 业务域窄接口放 `src/application/contracts/ServiceContracts.h`，表现层服务门面放同目录的 `PresentationContracts.h`（配套 DTO 在 `PresentationTypes.h`）；不要恢复旧的 `include/common/library_api.h` 聚合头。
- 读取型 DTO 与服务实现解耦，例如 `DashboardSnapshot`、`NotificationSnapshot`、`LoanOverview`；不要把 `QWidget`、SQL 查询或连接对象放进应用层接口。

涉及远程接口时，对照 `src/network/Json.cpp`、`RemoteServiceRegistry` 与 `src/server/Api.cpp` 检查字段和错误码。服务端根据令牌确认操作者，校验角色和数据归属。写接口还要核对重复提交、版本递增和审计记录。

### 3.3 数据库变更

- 数据库脚本改动必须可重复执行；应用启动迁移放在 `MigrationManager::migrate()`，并保持可重入。
- 需要新增列/表/外键时，同时更新 `sql/` 脚本、启动迁移、MySQL 仓储和测试仓储；涉及数据域变化时说明版本号管理。
- 不直接修改用户已有数据库结构或数据；迁移必须考虑旧结构、孤立外键和失败回滚，发布前备份数据库。
- 任何 SQL 权限变更、演示账号或连接变量变化同步更新 [database.md](./database.md)。

## 4. Git 工作流

### 4.1 分支

- 从最新主分支创建短生命周期分支：`feature/<域>-<主题>`、`fix/<域>-<主题>`、`docs/<主题>`；例如 `feature/books-pagination`。
- 每个分支只解决一个目标；不要在同一分支混入其他人的无关重构或格式化。
- 每日开始工作前同步上游分支；推送前确认工作区没有构建产物、数据库文件、密码或个人配置。

### 4.2 提交

- 提交信息使用清晰的祈使句并带范围，例如 `feat(books): support paginated catalog query`、`fix(circulation): return conflict on stale loan`、`docs: add architecture diagrams`。
- 一个提交应能说明“为什么”和“改了什么”；不要把大规模移动与业务改造混在一个不可审阅的提交里。
- 禁止提交：数据库凭据、`LIBRARY_DB_PASSWORD` 值、`database.ini`（首次运行向导生成的本机配置）、`build/`、`.env`、个人绝对路径、临时调试文件。

### 4.3 Pull Request / 合并前检查

PR 描述建议包含：目标与范围、影响模块、接口/数据迁移、测试命令与结果、截图或手工验证路径、已知限制。合并前至少满足：

1. 架构负责人或至少一名跨模块成员审阅公共层/契约变更；
2. `cmake -S . -B build && cmake --build build --parallel 2` 成功；
3. `ctest --test-dir build --output-on-failure` 默认测试全部通过；
4. 新行为有测试（含权限拒绝、错误传播、分页/空状态等边界）；
5. 文档与迁移脚本已同步；没有新增编译警告或无关格式化差异；
6. 不绕过应用层授权、不把 SQL 放进页面、不引入反向依赖。

### 4.4 冲突处理

- 合并上游后逐文件理解冲突双方意图，保留公共契约和分层边界；不要简单选择 `ours`/`theirs` 覆盖他人工作。
- 契约/迁移冲突优先与对应域负责人确认，再运行全量构建和测试。
- 处理冲突后检查编码为 UTF-8，避免中文提示/文档变成问号；不要提交自动生成的临时文件。

## 5. 验证与测试

### 5.1 默认命令

```powershell
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

默认构建包含以下 13 个测试目标。

- `network_test` 覆盖网络编解码和远程代理；
- `presentation_contracts_test` 覆盖本地和远程服务装配；
- `connection_settings_test` 覆盖单机数据库配置持久化；

- `application_contracts_test`：`OperationResult`、`ErrorCode`、`PageRequest/PageResult` 基础契约；
- `application_quality_test`：授权矩阵、错误传播、完整分页、借阅范围、首页/通知读模型；
- `authapplicationservice_test`：登录、失败会话清理、基础权限；
- `team1_book_service_test` / `team1_books_test`：图书服务、目录/详情页面；
- `team2_circulation_test` / `team2_borrow_page_test`：借阅/预约服务与借阅页面；
- `team3_users_test`：读者/馆员/管理员账号维护、超级管理员边界与密码；
- `team4_statistics_test`：统计汇总、趋势、排行；
- `page_widgets_test`：首页角色显示、读者管理页面、人员管理页面刷新与权限显示。

页面测试使用 `QT_QPA_PLATFORM=offscreen`，不依赖真实显示器。MySQL 集成测试默认关闭；需要时按 [database.md](./database.md) 启用并报告实际结果，不能把“跳过”写成“通过”。

网络联调使用独立的 `python tests/network/integration.py build/network`，最后一个参数替换为实际构建目录。脚本启动临时 MySQL 和服务进程，验证并发借阅、权限拒绝、令牌失效等路径。依赖与命令见[网络版指南](./network.md#6-从源码构建和测试)。

### 5.2 测试编写约定

- 服务层优先使用 `InMemoryStore`；验证错误传播时在 `FaultyStore` 注入失败并断言 `!result.ok`、`ErrorCode` 和消息语义，而不是只断言空列表。
- 权限测试同时覆盖匿名、普通读者、馆员、普通管理员、初始超级管理员等角色；不要把“按钮禁用”当作授权测试。
- 页面测试验证渲染、信号、空状态和错误提示；业务规则在应用服务测试中验证。
- 新增持久化接口时同步更新内存仓储，避免测试与真实 MySQL 行为脱节；真实 MySQL 事务回归需要单独在配置环境执行并记录。

## 6. 沟通、评审与交接

### 6.1 异步协作约定

- 每天同步一次进度：已完成、进行中、阻塞项、需要谁确认；阻塞超过半天应主动提出，不默默等待。
- 提交评审前附上复现步骤/测试命令；讨论接口时给出 DTO 字段、错误码、调用方和兼容影响，不只发截图。
- 对公共层、数据库迁移、权限规则或跨模块行为有疑问时，先发最小变更提案，确认后再大规模改动。
- 代码评审关注：规则是否在正确的层、是否强制授权、失败是否传播、是否完整加载/分页、是否有测试、是否保留历史数据、文档是否同步。

### 6.2 交接清单

模块或任务交接必须说明：

1. 修改/新增的文件与所属构建目标；
2. 使用的服务契约、端口、DTO 和错误码；
3. 是否修改公共层、`CMakeLists.txt`、`ApplicationServices`/`ServiceRegistry` 或 `MainWindow`；
4. 是否涉及数据库表/字段/迁移/版本号或权限规则；
5. 已运行的构建/测试命令和结果，未运行的验证及原因；
6. 已知边界、临时决定和下一步建议；
7. 文档更新位置（架构、模块、数据库或协作指南）。

### 6.3 完成定义（Definition of Done）

一个任务只有同时满足以下条件才可标记完成：

- [ ] 业务规则在应用服务或领域层，页面只编排/渲染交互；
- [ ] 网络改动已核对客户端与服务端契约、权限、错误码和联调结果；
- [ ] 写操作传入 `Session` 并在入口授权，错误码语义明确；
- [ ] 读操作返回 `QueryResult`，分页/全量加载策略明确且不吞错误；
- [ ] 接口、仓储、依赖注入和 `CMakeLists.txt` 同步更新；
- [ ] 新行为、权限拒绝、失败传播与边界场景有测试并通过；
- [ ] 未提交密码/构建产物/临时文件，编码为 UTF-8；
- [ ] 文档与实现同步，交接说明写明已知限制。

## 7. 文档维护分工

| 文档 | 维护内容 |
|---|---|
| [README.md](../README.md) | 项目定位、快速开始、文档索引和能力概览 |
| [architecture.md](./architecture.md) | 架构图、分层规则、依赖方向、关键机制、架构边界 |
| [network.md](./network.md) | 网络版启动、Qt Creator 联调、接口和集成测试 |
| [database.md](./database.md) | 首次运行连接配置与持久化、初始化、表职责、迁移、事务、同步和数据库验证 |
| [modules.md](./modules.md) | 各业务域页面/服务/仓储/规则/测试清单 |
| [collaboration.md](./collaboration.md) | 责任域、接口变更、Git 流程、评审、交接和完成定义 |
| [project_presentation.md](./project_presentation.md) | 答辩演示路径和讲解提示 |

文档变更与代码变更一起评审；发现实现与文档不一致时，以当前代码为事实先修正文档，再决定是否需要后续修复，并在 PR 中注明差异。
