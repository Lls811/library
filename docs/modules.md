# 业务模块说明

本文按业务域汇总页面、应用服务、仓储实现、规则和测试，替代分散的历史团队说明。架构分层见 [architecture.md](./architecture.md)，数据库细节见 [database.md](./database.md)。

## 1. 模块总览

| 业务域 | 主要页面 | 应用服务 | MySQL 仓储 | 主要表 |
|---|---|---|---|---|
| 图书与分类 | `BooksPage`、`BookDetailPage`、`BookPage`、`KindPage` | `BookApplicationService` | `MySqlBookRepository`、`MySqlKindRepository` | `books`、`kinds` |
| 借阅与预约 | `BorrowPage` | `LoanApplicationService` | `MySqlLoanRepository`、`MySqlReservationRepository` | `loans`、`reservations` |
| 认证与用户 | `LoginPage`、`ReaderManagementPage`、`WorkerManagementPage` | `AuthApplicationService`、`UserApplicationService` | `MySqlAuthenticationRepository`、`MySqlUserRepository` | `users`、`users_profile`、`readers`、`workers`、角色表 |
| 统计与系统运营 | `DashboardPage`、`StatisticsPage`、`SettingsPage`、`NoticesPage`、`AuditPage` | `StatisticsApplicationService`、`SettingsApplicationService`、`NoticeApplicationService`、`AuditApplicationService`、`DashboardApplicationService`、`NotificationApplicationService` | `MySqlStatisticsRepository`、`MySqlSettingsRepository`、`MySqlNoticeRepository`、`MySqlAuditRepository` | `system_settings`、`notices`、`audit_logs` |

业务写方法接收 `Session`，在应用服务入口校验权限。网络版由服务端从令牌恢复操作者；所有列表/分页读取返回 `QueryResult<T>`，失败时向上传播，不把错误显示成空数据。领域模型位于 `src/domain/`，公共结果/分页/会话位于 `src/common/`。

## 2. 图书与分类

网络版用 `GET /books` 分页读取目录元数据，按需获取封面。编辑图书前读取详情并保留 `version`，提交旧版本会收到 409，应重新读取后核对改动。

- **浏览**：目录支持分类、书名/作者/出版社/ISBN、可借/下架筛选；详情展示元数据、数据库封面、可借状态、借阅/预约入口。封面由 `BookCover` 公共控件从 `Book.coverData` 渲染，无封面时显示占位。
- **管理**：`BookPage` 支持新增、编辑、下架/恢复、删除前的表单校验；编辑框可选择/清除封面图片并预览，图片压缩后写入 `books.cover_data`（`cover_path` 只存文件名），多客户端看到同一张封面；`KindPage` 支持分类新增、编辑、启停、删除：主操作按钮为「保存分类」，清空输入的按钮明确叫「清空表单」（不会写库），新增成功后保持「新增分类」模式并清空表单，编码/名称重复或无权管理时弹出明确原因，不会表现为「点了保存没反应」。
- **封面格式**：文件选择器的过滤器与提示由 `QImageReader::supportedImageFormats()` 动态生成，只列出本机 Qt 真正能解码的格式（缺少 `qwebp` 插件时不列 WEBP，并提示另存为 PNG/JPG）；`BookCover::fromFile` 用 `QImageReader` 读取、处理 EXIF 旋转、等比缩放至 800×1200、透明铺白，优先编码为 Qt 内置的 PNG（>4 MB 时降级 JPEG 或缩小尺寸），入库前自检字节可解码，保证「能上传即可显示」。旧库仅存本地路径的封面在编辑时自动转码入库。
- **分类生效链路**：新增分类在 `core` 版本行锁保护的事务中复核编码/名称唯一性并在编号撞车时重新分配 `max(id)+1`，成功后按名称读回真实编号。`MainWindow::refreshCategorySources()` 把 `queryKinds(true)` 注入目录筛选并刷新 `BookPage` 下拉，与图书查询成败解耦；登录/重新登录、切换到目录/图书管理/分类管理页、`kindsChanged` 信号、`core` 版本轮询都会调用它，因此重启或换账号后不会退回「只有 books 里旧分类」的状态，`BookPage` 的分类下拉/筛选框也随之刷新。分类写操作的无权限提示明确指向「分类/馆员」。
- **规则**：书名/总量/分类校验；总量不能小于已借出册数；已有借阅或预约历史的图书不能物理删除；借空的图书可预约；分类改名同步关联图书；停用分类不能用于新增图书，但已有图书仍可编辑。
- **授权**：图书/分类所有写操作要求 `canManageBooks`；未登录返回 `Unauthenticated`，读者等无权角色返回 `Forbidden`。
- **错误与完整加载**：`BookApplicationService::searchBooks` 返回带 `totalItems` 的 `QueryResult`；`searchAllBooks` 用于目录/详情需要全量书目的场景；`summary()` 也返回 `QueryResult<StockSummary>`。
- **测试**：`team1_book_service_test` 覆盖字段保存、分页/下架恢复、分类改名及冲突；`team1_books_test` 覆盖目录筛选（含空分类出现在筛选器）、搜索、空状态、详情、借阅权限按钮与入库封面字节渲染，以及支持格式清单、不支持格式的报错提示、各格式上传渲染与透明图铺白；`page_widgets_test` 覆盖分类新增后保持新增模式、连续新增不覆盖、「清空表单」不写库且不存在误导性按钮、无权账号的禁用提示；`team1_book_service_test` 覆盖管理员被拒且提示含「分类/馆员」；真实 MySQL 集成测试覆盖分类写入→查询读回→重名拒绝→编号并发重分配，以及新增分类在 `queryKinds(true/false)`、`findKindByName`、`validate/addBook` 全链路可见。

主要文件：`src/application/BookApplicationService.*`、`src/application/ports/Repositories.h`、`src/infrastructure/repositories/MySqlBookRepository.*`、`src/presentation/pages/{bookspage,bookdetailpage,bookpage,kindpage}.*`。

## 3. 借阅与预约

### 3.1 操作与规则

- **借书**：读者存在且启停/黑名单合法（应用层 `requireBorrowableReader` 与仓储事务双重拦截，借阅/预约/续借统一生效）；图书未下架且有库存；同一读者没有未归还的同一本书；有待取预约时必须由预约读者办理。成功后新增借阅记录、按「总量 − 未归还借阅数」重算可借数、履约本人待取预约、递增版本。
- **还书**：标记已归还并记录归还日期，按未归还借阅记录重算可借数（不再做 `available+1` 增量回调），按队列顺序把 `Waiting` 提升为 `Ready`；重复归还不会重复增加库存。借/还事务与图书编辑保存都以 `loans` 为唯一真相，历史库存漂移在首次借还或启动时自动纠正。
- **续借**：已逾期、达到 `maxRenewals`、或存在其他读者排队（`Waiting`/`Ready`）时拒绝；通过后应还日期在原到期日上增加 `loanDays`，续借次数加一。
- **预约/取消**：只有 `available == 0` 的图书允许预约；同一读者同一本书不能重复进行中预约；`Waiting → Ready → Fulfilled`，`Waiting/Ready` 可取消为 `Cancelled`；释放 `Ready` 或还书时按排队顺序补充可晋升名额。
- **规则来源**：借阅期限、最大续借次数、每日逾期罚金来自 `SettingsApplicationService` 当前设置；规则通过 `IInformationService` 注入。
- **逾期与罚金**：未归还按当前日期、已归还按归还日期计算；罚金 = 逾期天数 × 每日罚金（分），页面格式化为元。

### 3.2 查询、筛选与概览

- `LoanApplicationService::borrowBook/returnBook/renewBook/reserveBook/cancelReservation` 都要求显式 `Session`；`canActForReader` 限制读者只能操作本人（业务层仍允许馆员代读者办理，但桌面端馆员借阅管理页不再暴露代办入口）；管理员不再处理借阅/预约。
- `searchLoans(session, BorrowQuery)` 返回 `QueryResult<LoanView>`；`status=4` 的七天内到期筛选在应用层完成，并强制读者范围。`currentLoans`、`reservations` 返回 `QueryResult`。
- `overview(session, readerId)` 返回 `LoanOverview`：当前借阅数、七天内到期数、逾期数、可借册数；`BorrowPage` 只渲染结果。
- 管理员不具备借阅业务权限（统计员角色已移除）；本地查询将读者范围限定为本人。网络版读者传入其他人的 `readerId` 时，服务端拒绝并返回 403。
- 右上角通知由 `NotificationApplicationService` 统一计算逾期和七天内到期提醒；借阅成功后页面发出 `loansChanged`，主窗口刷新首页、图书目录和通知。

### 3.3 页面与测试

- `BorrowPage` 在读者侧为“我的图书馆”（我的借阅 + 预约队列 + 阅读历史 + 个人四格概览），在馆员侧为“借阅管理”（借阅记录 + 预约队列）；馆员端不再有借阅历史页签、选择读者/选择图书与代办借还续借控件，改为「发送图书借阅到期提醒」按钮，由 `NoticeApplicationService::sendDueReminder` 汇总七天内到期/逾期借阅并发布公告。管理员不进入借阅办理页面。
- **表现层按钮与权限一致性**：管理员登录后隐藏「数据总览」导航项并直接进入首个可见页（人员管理），不加载首页读模型；通知菜单的逾期/到期条目、图书抽屉的「图书管理」按钮均按角色过滤，首页快捷按钮文案与馆员职责一致（「借阅管理」）。`BookDetailPage::setActionRole` 按登录角色切换操作区：读者显示「办理借阅 / 无库存时预约」，馆员显示「查看书本借阅情况 / 编辑图书」（分别跳到借阅管理页按图书编号筛选、图书管理页直接打开该图书编辑表单），管理员不显示业务按钮。`team1_books_test` 与 `team2_borrow_page_test` 覆盖上述按钮可见性、跳转信号与筛选。
- 主要文件：`src/application/LoanApplicationService.*`、`src/infrastructure/repositories/MySqlLoanRepository.*`、`src/presentation/pages/borrowpage.*`。
- 测试：`team2_circulation_test` 覆盖借还续借预约、库存/队列/规则、错误码与权限；`team2_borrow_page_test` 覆盖借阅视图、筛选、概览和成功/失败信号。

## 4. 用户、账号与认证

### 4.1 用户维护

- 读者支持搜索、新增、编辑姓名/类型/电话/登录名、启用/停用、黑名单、修改密码；馆员支持搜索、新增、编辑工号/姓名/电话/账号/角色、启用/停用、修改密码。
- 新密码至少 5 个字符；登录名不区分大小写唯一；用户编号/工号冲突返回 `Conflict`。
- `UserApplicationService` 同时实现 `IUserService`、`IWorkerService`：读者维护要求 `canManageReaders`（仅馆员）；人员管理要求 `canManageWorkers`（管理员），其中普通管理员只可维护馆员，初始超级管理员可维护管理员账号。
- 普通管理员不能新增/编辑/启停/重置其他管理员，也不能把馆员提升为管理员；初始超级管理员不能降级或停用；不能停用当前登录账号。
- 读者/馆员/管理员修改本人密码允许自助；初始超级管理员可修改其他账号密码；越权返回 `Forbidden`。
- 人员管理页面 `WorkerManagementPage` 采用与图书管理页一致的模式：顶部搜索/角色/状态筛选、汇总与操作按钮、左侧表格 + 右侧详情、弹窗编辑、操作后刷新并聚焦当前人员。右下方「读者黑名单」面板通过 `UserApplicationService::blacklistedReaders()` 同步馆员维护的黑名单（含跨客户端版本轮询刷新）。
- 读者管理页 `ReaderManagementPage` 的黑名单列、按钮文案和借阅页读者下拉框均读取完整账号状态；`MySqlUserRepository::search` 会返回 `enabled`/`blacklisted`/`last_login` 等字段，黑名单变化通过 `dataChanged`/`loansChanged` 立即刷新借阅页、人员管理页、统计与首页。
- 数据库 `workers.is_super_admin` 由迁移在首次安装/升级时保障；初始超级管理员默认 `admin/admin`。
- 密码采用带随机盐的 **PBKDF2-HMAC-SHA256**（120,000 次迭代）保存，不存明文。

### 4.2 登录与权限

- `AuthApplicationService::authenticate` 校验用户名/密码、账号启用/黑名单状态，构建 `Session` 并记录最后登录时间；失败不会遗留已认证会话。
- `AuthApplicationService` 实现 `IAuthorizationService`：`canManageBooks`/`canManageReaders`（仅馆员）、`canManageWorkers`（管理员，含超级管理员）、`canManageAdministrators`（仅初始超级管理员）、`canManageWorker`/`canAssignWorkerRole`（管理员维护馆员；管理员账号仅超级管理员）、`canViewStatistics`（馆员/管理员）、`canActForReader`（读者本人或馆员）。
- `LoginPage` 和 `MainWindow` 根据权限控制入口。单机版由应用服务校验权限。网络版由 [Api.cpp](../src/server/Api.cpp) 对受保护请求重新校验账号与角色，应用服务继续检查业务权限。无效会话返回 401，越权返回 403。
- 主要文件：`src/domain/AccountSecurity.*`、`src/application/AuthApplicationService.*`、`src/application/UserApplicationService.*`、`src/infrastructure/repositories/MySqlUserRepository.*`、`MySqlAuthenticationRepository.*`、`src/presentation/pages/{loginpage,readermanagementpage,workermanagementpage}.*`。
- 测试：`authapplicationservice_test`、`team3_users_test`、`application_quality_test`、`page_widgets_test` 覆盖登录失败、角色权限矩阵、超级管理员边界、读者自助、重复账号、密码验证以及人员修改后的数据库/页面刷新。

## 5. 统计、系统设置、公告与日志

### 5.1 统计看板

- `StatisticsApplicationService` 通过 `IStatisticsRepository` 读取数据，`summary(session)` 返回 `QueryResult<Statistics>`，包含图书种类、馆藏总量、可借/已借册数、逾期记录、注册读者、在岗馆员 7 项指标。
- `dailyBorrows(session, days)` 返回近 7/30/90 天每日借阅量并补零；`topBooks(session, limit)`、`topCategories(session, limit)` 返回 `QueryResult<QPair<QString,int>>`。
- 统计查询要求 `canViewStatistics`，普通读者被拒绝，馆员和管理员可以查看（统计员角色已移除）。
- 页面 `StatisticsPage` 只负责指标卡、自绘趋势图和 Top10 表格；无数据或查询失败显示对应提示。

### 5.2 系统设置

- `SettingsApplicationService` 维护馆名、开馆/闭馆时间（`HH:mm`）、借阅期限（1~365 天）、最大续借次数（0~10 次）、逾期罚金（分/天）。
- 保存前校验：馆名非空、时间格式合法且开馆早于闭馆、数值范围、罚金非负；保存要求 `canManageWorkers`（管理员），写入 MySQL `system_settings` 并更新 `settings` 版本。
- `reload()` 在初始化、登录/切换到借阅页、版本同步时重新读取数据库；借阅规则通过 `IInformationService` 注入 `LoanApplicationService`。
- 页面：`SettingsPage`，新增/失败使用统一状态条，字段校验就近显示。

### 5.3 公告与通知

- `NoticeApplicationService` 支持公告列表、新增、编辑、删除、上架/下架；全部返回 `QueryResult`/`OperationResult`；写操作要求 `canManageWorkers`（管理员）。
- `NoticesPage` 只在管理端显示，支持空状态、删除确认和筛选提示；公告保存到 `notices`，成功后刷新通知中心。
- `NotificationApplicationService::load(session)` 生成 `NotificationSnapshot`：已发布公告、逾期提醒、七天内到期提醒；管理员只看公告，读者只看本人借阅，馆员看全部借阅提醒；由 `MainWindow` 渲染通知菜单和角标。

### 5.4 操作日志

- `AuditApplicationService::record(session, action, detail)` 由已认证会话调用，写入当前操作者显示名、动作、详情和时间；`entries()` / `page()` 返回 `QueryResult<AuditEntry>`，支持关键字过滤；`clear()` 仅管理员可调用。
- 日志持久化到 `audit_logs`，仓储保留最近 500 条；`AuditPage` 支持过滤、清除筛选、空状态和清空确认。
- 主要文件：`src/application/{Statistics,Settings,Notice,Audit,Dashboard,Notification}ApplicationService.*`、`src/infrastructure/repositories/MySqlSystemRepository.*`、`src/presentation/pages/{statisticspage,settingspage,noticespage,auditpage,dashboardpage}.*`。
- 网络版由服务端在业务成功后追加日志。服务端拒绝客户端提交的审计事件，日志失败不会撤销已提交的业务。
- 初始化脚本 `sql/library_mvp.sql` 只注入有登录账号的演示人员（读者 `id=2` 和初始超级管理员 `id=10000`），不再注入无账号读者及其关联借阅记录。
- 测试：`team4_statistics_test`、`application_quality_test`、`page_widgets_test`。

## 6. 已知边界

- 后台没有自动预约过期任务：`Ready` 待取书不会超时自动取消，也不锁定具体馆藏副本。
- 逾期罚金实时计算，不落库为罚款账单，也不提供缴费流程。
- 单机版依赖可信桌面环境。网络版使用服务端会话鉴权，HTTP 明文传输仅适用于可信内网。部署及网络集成测试见[网络版指南](./network.md)。
- 首页/通知/借阅概览的读模型已下沉，但管理页面（如图书管理、馆员列表）当前只加载第一页（最多 100 条），UI 尚未提供分页器。
