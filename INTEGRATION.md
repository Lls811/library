# 模块接入说明

当前代码按 `common / domain / application / infrastructure / presentation` 分层组织。构建入口为根目录的 `CMakeLists.txt`：`library_domain`、`library_application`、`library_infrastructure` 分别编译领域层、应用层和基础设施层，`library_core` 是供测试与可执行目标使用的接口聚合库，`BooksManagementSystem` 是桌面可执行目标。

## 目录与职责

```text
src/
├── common/
│   ├── ErrorCode.h / OperationResult.h
│   ├── Pagination.h / QueryResult.h / DataRevisions.h
│   └── Session.h / ApplicationContext.h
├── domain/
│   ├── Book.h          # Book、Kind
│   ├── Loan.h          # Loan、ReservationState、Reservation
│   ├── User.h          # Reader、Worker、WorkerRole
│   └── AccountSecurity.h/.cpp
├── application/
│   ├── BookApplicationService.h/.cpp       # 图书 + 分类
│   ├── LoanApplicationService.h/.cpp       # 借阅 + 预约规则
│   ├── AuthApplicationService.h/.cpp       # 登录与权限判断
│   ├── UserApplicationService.h/.cpp       # 读者与馆员账号维护
│   ├── Authorization.h                     # 统一授权端口与拒绝规则
│   ├── ApplicationServices.h               # ServiceRegistry 注入接口集合
│   ├── StatisticsApplicationService.h/.cpp
│   ├── SettingsApplicationService.h/.cpp
│   ├── NoticeApplicationService.h/.cpp
│   ├── AuditApplicationService.h/.cpp
│   ├── DashboardApplicationService.h/.cpp  # 首页读模型聚合
│   ├── NotificationApplicationService.h/.cpp # 通知范围与到期规则
│   ├── contracts/ServiceContracts.h
│   ├── dto/                                # Snapshot、Statistics、公告/日志记录等
│   └── ports/Repositories.h
├── infrastructure/
│   ├── ApplicationServices.h/.cpp           # 组合根
│   ├── mysql/                               # 连接、迁移、事务、版本、监视器
│   └── repositories/                        # MySql*Repository 实现
└── presentation/
    ├── mainwindow/
    ├── pages/
    ├── widgets/
    └── style/
```

## 接入规则

1. Qt 页面只包含 `presentation/`、`common/` 与 `application/` 服务头；`presentation/` 不包含 `infrastructure/` 或 SQL 头文件。
2. `src/main.cpp` 是唯一组合根入口：创建 `Infrastructure::ApplicationServices`，完成初始化/版本读取后，把 `Application::ServiceRegistry` 和启动结果注入 `MainWindow`。数据库版本轮询线程也由 `main.cpp` 创建，并通过 Qt 信号转发到窗口槽。
3. 应用服务通过 `application/ports/Repositories.h` 的接口访问数据。新增持久化能力时，先扩展端口，再在 `infrastructure/repositories/` 实现。
4. 所有写操作以 `const Session &actor` 作为显式操作者；应用服务入口通过 `IAuthorizationService` / `requirePermission` 返回 `Unauthenticated` 或 `Forbidden`，页面显隐只是交互体验，不是授权边界。
5. 所有列表/分页读操作返回 `QueryResult<T>`，同时携带 `ok / code / message / items / totalItems / request`；多页全量读取使用 `loadAllPages`，不再用空列表掩盖仓储失败，也不再在第一页静默截断。
6. 首页指标、推荐排序、通知范围、借阅筛选/概览等规则由应用服务和 Snapshot DTO 计算；页面只渲染读模型、响应交互并发出刷新信号。
7. 领域结构放在 `domain/`，公共结果/分页/查询结果/会话放在 `common/`，应用层输入输出结构放在 `application/dto/`。
8. 所有源码包含路径以 `src/` 为根，例如 `#include "application/LoanApplicationService.h"`，不使用旧的 `include/` 或 `team*` 路径。
9. 新增 `.cpp` 或带 `Q_OBJECT` 的页面头文件时，同步更新 `CMakeLists.txt` 中对应层目标；应用层不得反向依赖基础设施层。

## 验证

```powershell
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

MySQL 集成测试继续由 `LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS` 控制，默认关闭。
