# 项目答辩与演示指南

本文用于课程答辩、项目演示和功能验收，只保留演示路径与讲解重点。架构图与分层规则见 [architecture.md](./architecture.md)，数据库细节见 [database.md](./database.md)，业务规则见 [modules.md](./modules.md)。

## 1. 一分钟项目介绍

> 这是一个使用 C++17、Qt Widgets 和 MySQL 实现的桌面图书管理系统，覆盖读者、馆员和管理员三类角色（管理员包含系统首次安装自动创建的初始超级管理员）。系统把规则校验和授权集中在应用服务，页面只负责交互和展示；数据通过仓储接口访问 MySQL，核心写操作在事务中提交并递增版本，客户端通过版本轮询同步远端变化。

项目重点不是页面数量，而是 **业务规则放在哪一层、权限如何强制、失败如何传播、数据如何保持一致**。

## 2. 演示前准备

- MySQL Server 已启动，`sql/library_mvp.sql` 已执行；首次运行会在连接向导中填写并保存连接参数。
- 已执行构建和默认测试，参见 [README.md](../README.md#快速开始)。
- 准备初始超级管理员账号 `admin / admin` 和读者账号 `reader / 123456`（仅演示数据，演示前可按实际初始化脚本核对；数据库启动迁移会在首次安装时自动保障初始超级管理员存在）。
- 如需展示多客户端同步，提前启动第二个客户端实例并登录不同账号；如需展示统计，准备至少几条图书和借阅记录。

## 3. 推荐演示流程

| 步骤 | 操作 | 讲解重点 |
|---|---|---|
| 1. 读者登录 | 使用读者账号登录，浏览首页、图书目录和详情，进入“我的图书馆” | `LoginPage` → `MainWindow::login` → `AuthApplicationService::authenticate`；读者只能看本人借阅/预约，页面按权限显示入口 |
| 2. 越权与规则 | 尝试让读者调用馆员操作（或查看代码/测试中的 `Forbidden` 用例），说明导航隐藏不是唯一防线 | 写操作显式传入 `Session`，应用服务入口通过 `IAuthorizationService` 拒绝；错误返回 `Forbidden/Unauthenticated` |
| 3. 馆员维护图书 | 切换馆员账号，新增/编辑图书、维护分类、下架/恢复图书 | `BookPage`/`KindPage` → `BookApplicationService` → 仓储端口 → `MySqlBookRepository`；库存不能小于已借出量，有借阅历史不可物理删除 |
| 4. 借阅与归还 | 为读者办理借书，观察库存和借阅表格变化；归还一本后查看预约队列 | 借阅仓储在事务中校验读者/图书/库存/重复借阅并扣库存；归还恢复库存并按 `Waiting → Ready` 晋升预约 |
| 5. 预约流程 | 对无库存图书预约，归还后展示待取状态；再尝试非法重复预约/有库存预约 | 预约规则在 `LoanApplicationService` 与仓储事务中；错误码区分 `Validation/Conflict/NotFound` |
| 6. 管理端运营 | 切换管理员，修改系统设置（如借阅期限）、发布公告，再查看通知中心和操作日志 | `SettingsApplicationService` 缓存并持久化规则；公告/日志服务返回 `QueryResult`/`OperationResult`；日志记录操作者、动作和详情 |
| 7. 统计看板 | 打开统计看板，切换 7/30/90 天区间，查看 Top 图书/分类 | 统计服务通过 `IStatisticsRepository` 查询并返回 `QueryResult<Statistics>`；读者无权访问，馆员和管理员可查看 |
| 8. 同步与边界（可选） | 启动第二个客户端，在一个客户端修改图书或公告，观察另一个客户端刷新 | `DatabaseRevisionWatcher` 每 2 秒读取 `data_revisions`；`main.cpp` 启动轮询线程并通过信号通知 `MainWindow` 刷新 |

## 4. 答辩讲解主线

### 4.1 架构与依赖

- 讲解 [architecture.md](./architecture.md) 的总体架构图：`main.cpp` 是本地模式的组合根，创建基础设施 `ApplicationServices`，把 `ServiceRegistry` 注入 `MainWindow`；页面不依赖 MySQL 或仓储实现。`ServiceRegistry` 只暴露 `I*Facade` 服务契约接口，本地装配与 `RemoteServiceRegistry` 网络装配可互换，后者通过 HTTP API 连接独立的 LibraryServer。
- 说明构建目标：`library_domain` → `library_application` → `library_infrastructure`，`library_core` 聚合；应用层可脱离基础设施用内存仓储测试。

### 4.2 规则、授权与错误

- 授权集中在 `AuthApplicationService` 实现的 `IAuthorizationService`；所有写操作以 `Session` 为操作者，在应用服务入口强制校验。
- 角色职责：馆员负责图书、分类、读者、借阅/预约业务；管理员管理馆员、系统设置、公告与审计；初始超级管理员归为管理员类别，额外可管理管理员账号，且不能被降级或停用。
- 写操作返回 `OperationResult(ok, message, ErrorCode)`；读操作返回 `QueryResult<T>(ok, code, message, items, totalItems, request)`。
- 首页统计/推荐、通知范围/到期提醒、借阅筛选/概览都由应用服务生成读模型，页面不自行遍历业务集合。
- 仓储失败会向上传播；页面显示错误，不会把失败显示为“暂无数据”或全零统计。

### 4.3 数据一致性与多客户端

- 核心业务写入在 `DatabaseTransaction` 中执行，同时校验/写入记录、更新库存/预约状态并递增 `data_revisions` 的版本号。
- 编辑/删除已有数据会比对原始记录，冲突时返回 `Conflict`；核心版本行锁串行化当前规模下的写事务。
- 客户端通过版本轮询刷新受影响的图书、借阅、设置、公告、日志和通知；直接 SQL 修改或旧客户端不会触发版本保护。

### 4.4 当前限制

答辩中可主动说明以下边界：

- 应用进程内授权，不是服务端安全网关；MySQL 应部署在可信网络。
- 预约 `Ready` 没有自动超时、不锁定实体副本；罚金实时计算、不落库和缴费。
- 管理页面部分列表尚未接 UI 分页器；默认测试使用内存仓储，真实 MySQL 集成测试默认关闭。
- 领域结构仍使用 Qt 值类型，后续可进一步拆分纯领域实体与认证 DTO。

完整列表见 [architecture.md](./architecture.md#6-架构边界与后续演进) 与 [modules.md](./modules.md#6-已知边界)。

## 5. 常见问题速答

**Q：为什么页面不直接调用仓储？**
页面只负责交互和展示；规则、授权和错误转换在应用服务，避免同一规则在多个 Qt 页面重复且难以测试。

**Q：权限在哪里校验？**
`IAuthorizationService` 定义策略，`AuthApplicationService` 实现；馆员负责日常业务，管理员负责系统管理，普通管理员不能管理管理员；初始超级管理员通过 `isSuperAdmin` 标记管理管理员账号，仍归为管理员类别。写方法和借阅查询在应用服务入口校验，Qt 导航显隐只是体验层。

**Q：列表读取失败为什么不会返回空列表？**
统一返回 `QueryResult<T>`，`ok=false` 携带错误码和消息；多页全量读取使用 `loadAllPages`，任一页失败都会传播错误。

**Q：多客户端如何同步？**
MySQL `data_revisions` 保存四个域版本；独立线程每 2 秒读取并通过信号通知主窗口，主窗口按域重新查询并刷新页面。

**Q：测试覆盖哪些内容？**
默认 13 个 Qt Test 目标覆盖表现层服务契约与本地/远程装配、认证权限、图书/借阅/用户/统计服务、页面控件、错误传播、分页、首页/通知读模型；MySQL 集成测试按选项开启，细节见 [database.md](./database.md#7-验证)。

## 6. 相关材料

- [项目总览与快速开始](../README.md)
- [项目架构说明（含架构图）](./architecture.md)
- [数据库与持久化说明](./database.md)
- [业务模块说明](./modules.md)
- [开发与协作指南](./collaboration.md)
- [数据库初始化 SQL](../sql/library_mvp.sql)
