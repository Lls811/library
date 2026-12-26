# 队员 4：统计与系统信息 模块说明

## 一、模块定位

统计模块只**读取**业务数据，不修改图书库存和借阅记录；系统设置模块负责维护图书馆的
开放时间和借阅规则。二者都通过 `include/common/library_api.h` 中的
`IStatisticsService` / `IInformationService` 接口对外提供服务，不直接操作其他成员的页面。

## 二、文件清单

| 文件 | 作用 |
|---|---|
| `include/team4_statistics/statisticsservice.h` | `StatisticsService`，实现 `IStatisticsService` |
| `src/team4_statistics/statisticsservice.cpp` | 7 项汇总、每日借阅量、热门图书/分类 |
| `include/team4_statistics/statisticspage.h` | 统计看板页面 + 自绘趋势图 `TrendChart` |
| `src/team4_statistics/statisticspage.cpp` | 指标卡、趋势图、Top10 表格 |
| `include/team4_statistics/informationservice.h` | `InformationService`，实现 `IInformationService` |
| `src/team4_statistics/informationservice.cpp` | 系统设置读写与校验（`QSettings` 持久化） |
| `include/team4_statistics/settingspage.h` | 系统设置页面 |
| `src/team4_statistics/settingspage.cpp` | 设置表单、保存/还原 |
| `tests/team4_statistics/statistics_test.cpp` | Qt Test 单元测试（5 个用例） |
| `sql/team4_statistics.sql` | `system_settings` / `notices` / `audit_logs` 建表 |

## 三、功能说明

### 统计看板（Manager）

- **7 个指标卡**：图书种类、藏书总量、可借册数、已借册数、逾期记录、注册读者、在岗馆员；
- **借阅趋势**：近 7 / 30 / 90 天每日借阅量柱状图，没有借阅的日期补 0；
- **热门图书 Top10**：按累计借阅次数排序；
- **热门分类 Top10**：按图书分类聚合借阅次数；
- **刷新**：切换区间或点击刷新按钮即时重算。

### 系统设置

- 馆名、开馆/闭馆时间（`HH:mm`）；
- 借阅期限（1~365 天）、最多续借次数（0~10 次）、逾期罚金（元/天）；
- 保存前做合法性校验：馆名非空、开馆早于闭馆、数值范围；
- 保存后写入 `QSettings`，重启程序仍生效。

## 四、接口与数据来源

`StatisticsService` 构造时接收四个只读引用：

```cpp
StatisticsService(const QList<Book> &books,
                  const QList<Loan> &loans,
                  const QList<Reader> &readers,
                  const QList<Worker> &workers);
```

数据由 `MainWindow` 在登录后传入，因此统计结果和「图书管理」「借还管理」中的表格始终一致。

判定规则：

- **已借册数** = 未归还的借阅记录数（`returned == false`）；
- **逾期记录** = 未归还且 `dueDate < 今天`；
- **可借册数** = 所有图书 `available` 之和；
- **在岗馆员** = `Worker::enabled == true` 的数量。

## 五、测试

```bash
ctest --test-dir build -R team4 --output-on-failure
```

用例覆盖：

1. `summaryCounts`：7 项汇总数字；
2. `summaryExcludesArchivedBooks`：已下架图书不计入馆藏统计；
3. `topBooksOrdering`：热门图书排序与并列处理；
4. `topCategories`：分类聚合；
5. `dailyBorrowsFillsMissingDays`：趋势按天补 0。

## 六、截图

> 提交前替换为实际截图。

- `docs/screenshots/team4_statistics.png`：统计看板（管理员登录后）
- `docs/screenshots/team4_settings.png`：系统设置页

## 七、已知问题 / 后续可做

1. 系统设置、公告和操作日志目前用 `QSettings` 持久化，未接入 `system_settings` / `notices` / `audit_logs` 表；三张表的 SQL 脚本已准备好（接入方式见 `INTEGRATION.md` 第六节）；
2. 公告管理端已有增删改、上架/下架，但读者端公告展示入口尚未接入；
3. 操作日志当前记录登录、退出和借阅相关操作（借书、还书、续借、预约、取消预约），图书维护、密码修改等操作尚未全部接入；
4. 趋势图用 `QPainter` 自绘，没有引入 Qt Charts，避免增加 CMake 依赖；
5. 统计页在管理员、馆员和统计员登录时显示，普通读者不显示（权限由 `Session::canViewStatistics()` 控制）；
6. 系统设置、公告管理、操作日志入口仅管理员可见（`Session::canManageWorkers()`）。

## 八、交接说明

- 新增文件：见第二节；
- 使用的公共接口：`IStatisticsService`、`IInformationService`、`Book`、`Loan`、`Reader`、`Worker`；
- 是否需要新增数据库表：可选（`system_settings`、`notices`、`audit_logs`，脚本已提供）；
- 页面打开方式：「统计看板」「系统设置」两个 Tab，由队长在 `mainwindow.cpp` 集成；
- 是否修改 `library_api.h`：没有；
- 未完成内容：公告/日志界面、设置入库。

## 九、公告管理与操作日志（扩展）

在统计看板和系统设置之外，本模块还实现了 README 第七项里的“系统公告和操作日志展示”：

### 公告管理（NoticesPage）

- 公告的新增、修改、删除、上架/下架；
- 列表显示编号、标题、状态、发布时间；
- 公告保存在 `QSettings` 的 JSON 数组里，重启不丢；
- 仅管理员可见（页签按 `canManageWorkers()` 控制）；
- 目前只有管理端页面，读者端公告展示尚未接入。

### 操作日志（AuditPage）

- 表格显示时间、操作人、操作、详情，支持关键字过滤和清空；
- 登录、退出由 `MainWindow::login()` / `logout()` 调用 `audit()` 写入；
- 借书、还书、续借、预约、取消预约由借阅页发出 `auditRequested` 信号，MainWindow 接收后写入；
- 只保留最近 500 条，`QSettings` 持久化；
- 用于答辩时演示“谁在什么时候做了什么”。

### 新增文件

- `include/team4_statistics/noticespage.h`、`src/team4_statistics/noticespage.cpp`
- `include/team4_statistics/auditpage.h`、`src/team4_statistics/auditpage.cpp`

### 权限

- 公告管理、操作日志：仅管理员（`canManageWorkers()`）可见；
- 统计看板：非普通读者（`canViewStatistics()`）可见；
- 系统设置：仅管理员。