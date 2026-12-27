# Books Management System

基于 **C++17、Qt Widgets 和 MySQL** 的桌面图书管理系统，面向读者、馆员和管理员，覆盖图书浏览与维护、借阅/预约、读者与馆员账号、统计看板、系统设置、公告、通知和操作日志。管理员分为普通管理员与系统首次安装自动创建的初始超级管理员（权限类别仍为管理员）。

## 当前能力

- **读者**：浏览图书目录与详情；查看个人借阅、预约和阅读历史；为本人办理借阅、预约、取消等操作。
- **馆员**：管理图书、分类和读者，查看借阅与预约记录、发送到期提醒并查看统计看板。
- **管理员**：负责系统管理：管理馆员账号、系统设置、公告、操作日志和统计；不再管理图书、分类、读者或借阅业务，也不能管理其他管理员账号。
- **初始超级管理员**：首次安装时自动创建，`isSuperAdmin` 标记归为管理员类别，唯一额外职责是管理管理员账号（新增/编辑/启停/重置密码），不能被降级或停用。
- **多客户端协同**：通过 MySQL 事务、数据版本号和轮询刷新，保证共享数据一致并提示远端变化。

## 网络版

使用 [网络版部署指南](./docs/network.md) 配置服务端数据库。可信局域网内可以通过 HTTP 直接连接，示例中的 `192.168.1.100` 请替换成服务器的实际内网 IPv4 地址。

```powershell
# 服务端电脑
.\LibraryServer.exe --host 192.168.1.100 --port 8080
# 客户端电脑
.\LibraryClient.exe --server http://192.168.1.100:8080
```

原桌面程序也可使用 `--mode remote --server http://192.168.1.100:8080`。HTTP 明文传输登录密码和令牌，请勿开放到公网。

## 本地模式快速开始

1. 准备 MySQL 并导入初始化脚本，参见 [数据库与持久化说明](./docs/database.md#1-环境与初始化)。初始超级管理员默认账号为 `admin / admin`，读者演示账号为 `reader / 123456`。
2. 首次启动时在弹出的连接向导中填写 MySQL 主机、端口、库名、用户名和密码；测试通过后自动保存到本机用户配置目录，之后启动无需再设置环境变量。也可用 `.\scripts\run_library.ps1` 便捷启动。
3. 配置、构建并运行测试：

```powershell
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

桌面程序产物为 `build/Books Management System.exe`。默认测试使用 Qt offscreen 和内存仓储，共 13 个测试目标；真实 MySQL 集成测试通过 `LIBRARY_ENABLE_MYSQL_INTEGRATION_TESTS=ON` 启用，详见 [database.md](./docs/database.md#7-验证)。

## 架构概览

[总体架构图](./docs/architecture.md#2-总体架构图) · [高清 PNG](./docs/architecture.png) · [CMake 依赖](./docs/architecture.md#31-构建依赖图)

`LibraryClient` 与 `BooksManagementSystem` 共用 Qt 界面。网络版通过 HTTP 调用 `LibraryServer`，单机版在桌面进程内调用应用服务。两种模式使用同一套领域模型、仓储接口和 MySQL 实现。

- **表现层**：`MainWindow` 负责导航、页面编排和事件转发；页面负责渲染交互，不写 SQL、不承载业务规则，只依赖应用层的服务契约接口。
- **应用层**：10 个应用服务统一编排用例、强制 `Session` 授权、返回 `OperationResult` / `QueryResult<T>`，并生成首页、通知、借阅概览等读模型；`application/contracts/PresentationContracts.h` 定义表现层可见的 `I*Facade` 服务契约，`ServiceRegistry` 保存这些接口的引用和可选的远程会话接口。
- **基础设施层**：MySQL 连接、迁移、事务、仓储实现、`ApplicationServices` 组合根，以及 `remote/RemoteServiceRegistry` HTTP 客户端；单机版启动数据库轮询线程，网络版客户端通过定时器异步查询版本。
- **领域与公共层**：领域模型、密码安全策略、错误码、分页、查询结果、会话和数据版本 DTO。

完整分层图、借阅时序和层间约束见 [项目架构说明](./docs/architecture.md)。

## 文档索引

| 文档 | 内容 |
|---|---|
| [网络版部署与联调](./docs/network.md) | 启动参数与默认值、Qt Creator 配置、API、测试和打包 |
| [项目架构说明](./docs/architecture.md) | **架构主文档**：总体架构图、构建依赖图、分层职责、授权/查询/事务/同步机制、架构边界与新增功能检查清单 |
| [数据库与持久化说明](./docs/database.md) | MySQL 初始化与连接、表职责与 ER 图、启动迁移、事务并发、多客户端刷新、数据库验证 |
| [业务模块说明](./docs/modules.md) | 图书/借阅/用户/统计等模块的页面、服务、仓储、业务规则和测试清单 |
| [开发与协作指南](./docs/collaboration.md) | 责任域、接口变更流程、Git/PR 规范、评审清单、验证门槛、交接模板和完成定义 |
| [答辩与演示指南](./docs/project_presentation.md) | 演示准备、推荐展示流程、讲解重点和常见问题 |
| [源码阅读与架构速览](./docs/code_reading_guide.md) | 目录结构说明、模块/类关系图、启动流程图、按源码安排的阅读路线 |
| [数据库初始化 SQL](./sql/library_mvp.sql) | 建库、建表、权限目录与演示数据 |

## 项目结构

```text
src/
├── main.cpp                 # 单机入口，传入 --server 或 --mode remote 可切换到网络版
├── common/                  # ErrorCode、OperationResult、QueryResult、Pagination、Session、DataRevisions
├── domain/                  # Book、Loan、User 模型与 AccountSecurity
├── application/             # 应用服务、授权端口、ServiceRegistry、contracts(PresentationContracts/ServiceContracts)/dto/ports
├── infrastructure/          # 组合根、MySQL 连接/迁移/事务/版本、MySql*Repository、remote HTTP 代理
├── network/                 # client_main.cpp、客户端启动、JSON 编解码和版本轮询
├── server/                  # HTTP 路由、身份验证、会话和审计
└── presentation/            # MainWindow、Pages、Widgets、Style
```

## 质量约定

- **授权**：写操作以 `Session` 作为显式操作者，在应用服务入口校验并返回 `Unauthenticated` / `Forbidden`；页面显隐只改善体验。
- **错误传播**：列表/分页查询统一返回 `QueryResult<T>`，失败不会伪装成空数据或全零统计。
- **数据一致性**：核心写操作在仓储事务中完成校验、写入、库存/队列更新和版本递增；本地模式每 2 秒读取 `data_revisions`，网络模式通过 `/api/v1/revisions` 轮询。
- **测试基线**：默认 13 个测试覆盖服务契约与本地/远程装配、认证权限、图书/借阅/用户/统计服务、页面控件、错误传播和读模型；MySQL 集成测试默认关闭，启用后的现状见数据库文档。

### 当前边界

本地模式使用单进程桌面客户端，授权在应用进程内执行，不等同于服务端安全边界；MySQL 应部署在可信网络中。领域结构仍使用 Qt 值类型，部分管理列表暂未提供 UI 分页器，详细限制见 [architecture.md](./docs/architecture.md#6-架构边界与后续演进)。初始超级管理员默认密码 `admin` 必须在首次登录后修改。

网络模式下，桌面端无需数据库凭据。服务端默认监听本机 127.0.0.1，可用 `--host` 指定内网地址。当前使用单实例内存会话和请求去重，重启后需要重新登录。

## 参与开发

开始修改前请阅读 [开发与协作指南](./docs/collaboration.md)。核心要求：先约定接口/端口再并行实现、规则放应用服务而非页面、写操作必须传入并校验 `Session`、读操作显式传播失败、数据库迁移需可重入、PR 合并前必须完成构建与测试并同步文档。

## 历史说明

早期按 `include/`、`team*` 目录和 `LibraryDatabase` 单体类组织的说明已归档到 Git 历史；当前仓库统一采用 `src/` 分层结构、`MySql*Repository` 和 `*ApplicationService` 命名，不再保留旧的转发头或旧路径。
