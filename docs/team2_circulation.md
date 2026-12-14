# 队员 2：借阅业务模块说明

## 一、模块定位

借阅模块负责把「读者」和「图书」关联起来：借书、还书、续借、预约、逾期判断和库存同步。
它只读写 `loans` / `reservations` 两张表和 `MainWindow` 持有的 `books` / `loans` / `reservations`
内存列表，不改动图书、读者、统计等其它模块的内部实现。

数据流与 team1 / team3 保持一致：

```
BorrowPage（页面）
    -> BorrowService（校验 + 修改内存列表）
    -> MainWindow::saveData()
    -> LibraryDatabase::save()（落库）
```

页面不写 SQL，服务不弹窗、不读 `QSettings`，所有借阅规则集中在一处，方便测试。

## 二、文件清单

| 文件 | 作用 |
|---|---|
| `include/team2_circulation/borrowservice.h` | `BorrowService`、`BorrowRules`、`BorrowQuery`、`LoanView` |
| `src/team2_circulation/borrowservice.cpp` | 借/还/续借/预约/取消/查询/逾期罚金 |
| `include/team2_circulation/borrowpage.h` | `BorrowPage` 借阅管理页 |
| `src/team2_circulation/borrowpage.cpp` | 借阅记录、预约队列两个页签 |
| `tests/team2_circulation/borrow_service_test.cpp` | 服务层单元测试（14 个用例） |
| `tests/team2_circulation/borrow_page_test.cpp` | 页面测试（9 个用例，offscreen） |
| `sql/team2_circulation.sql` | `reservations` 建表 + `loans.renew_count` 升级 |
| `docs/team2_integration.md` | 给队长的接入说明与冲突点清单 |

## 三、业务规则

### 借书 `borrowBook(readerId, bookId)`

校验顺序（任何一步失败都返回中文提示，不改库存）：

1. 读者存在；
2. 读者未停用、未进黑名单；
3. 图书存在；
4. 图书未下架；
5. `available > 0`（无库存时提示可以先预约）；
6. 该读者没有这本书的未归还记录。

成功后追加一条 `Loan`（`dueDate = 今天 + 借阅期限`，`renewCount = 0`），`available--`；
如果该读者本人预约过这本书，预约自动置为 `Fulfilled`。

### 还书 `returnBook(readerId, bookId)`

找到未归还记录后置 `returned = true`、`returnDate = 今天`、`available++`（不超过总册数）。
按归还日结算逾期天数与罚金，并在提示里返回；同时把排队中的预约按先后晋升为 `Ready`。

### 续借 `renewBook(readerId, bookId)`

- 已逾期不能续借（先还再借）；
- 续借次数达到 `maxRenewals` 不能续借；
- 有其他读者在排队（`Waiting` / `Ready`）不能续借；
- 通过后 `dueDate += loanDays`，`renewCount++`（从原应还日期顺延，不是从今天重新算）。

### 预约 `reserveBook` / `cancelReservation`

- 只有 `available == 0` 的图书可以预约，有库存时提示“直接借阅即可”；
- 同一读者同一本书只能有一条进行中的预约；
- 预约状态流转：`Waiting`（排队中）→ `Ready`（待取书）→ `Fulfilled`（已借出）；
  `Waiting` / `Ready` 都能取消，取消后状态为 `Cancelled`；
- `Ready` 的数量不会超过当前可借册数；取消 `Ready` 或有人还书时，队首 `Waiting` 自动补位。

### 逾期与罚金

- 逾期判断：`!returned && dueDate < 今天`；
- 逾期天数：未归还按今天算，已归还按 `returnDate` 算，历史罚金不会随时间继续涨；
- 罚金 = 逾期天数 × 系统设置里的「逾期罚金（分/天）」，页面显示为 `X.XX 元`。

借阅期限、续借次数、罚金全部来自 `IInformationService`（队 4 的系统设置页），
未注入该服务时退化为默认值 30 天 / 1 次 / 0 分，保证单元测试不依赖注册表。

## 四、数据结构

```cpp
struct Loan {
    ...
    bool returned = false;
    int renewCount = 0;      // 新增：已续借次数
};

enum class ReservationState { Waiting, Ready, Fulfilled, Cancelled };

struct Reservation {
    int id = 0;
    int readerId = 0;
    int bookId = 0;
    QDate createdDate;
    ReservationState state = ReservationState::Waiting;
    QDate readyDate;          // 仅 Ready 有值
};
```

`Loan` 新字段在末尾且带默认值，现有的聚合初始化（例如 `{readerId, bookId, 借书日, 应还日, {}, false}`）仍然合法。

## 五、页面说明

`BorrowPage` 在读者侧作为独立的「我的图书馆」页面，在馆员侧作为「借阅管理」页面。它包含：

| 页签 | 内容 |
|---|---|
| 借阅记录 | 关键字 + 状态筛选；读者/图书下拉 + 借书；还书、续借、刷新；表格显示读者、图书、借书日、应还日、续借次数、状态、罚金；底部显示“当前借出/逾期/列表条数” |
| 预约队列 | 读者/图书下拉（只列借空的图书）+ 预约、取消预约；表格显示编号、读者、图书、预约日期、状态（排队中带名次）、到书日期 |
| 阅读/借阅历史 | 读者只看本人已归还记录，按归还日期倒序展示书名、作者和借还日期；馆员可查询全部历史 |

- 读者登录：隐藏“替谁办理”的下拉框，只看到本人记录，只能给自己借书和预约；
- 读者的「我的图书馆」页顶部展示当前借阅、未来 7 天到期、逾期未还、当前可借四项统计；首页仍独立用于搜索、分类和推荐；
- 馆员/管理员登录：可以替任意可用读者办理，也看到全部借阅与预约；
- 逾期状态用红色文字标出；表格默认选中第一行，还书/续借按钮只在选中未归还记录时可用；
- 页面通过 `loansChanged` / `reservationsChanged` 通知队长落库，通过 `auditRequested` 写操作日志。
- 右上角通知可直接跳转到借阅记录，并自动筛选逾期或未来 7 天内到期的项目。
- 借阅表格的「即将到期（7 天内）」筛选按当前日期计算，只显示未归还且应还日在今天至未来 7 天内的记录。

## 六、数据库

`sql/team2_circulation.sql` 可以重复执行：

- `reservations` 表：`id`、`reader_id`、`book_id`、`created_date`、`state`、`ready_date`，外加两个索引；
- `loans` 增加 `renew_count`：MySQL 8 不支持 `ADD COLUMN IF NOT EXISTS`，脚本先查
  `information_schema` 再决定是否 `ALTER`；
- 应用启动时 `LibraryDatabase::createSchema()` 也会补建表、补列，旧库无需手工迁移。

保存链路：`MainWindow::saveData()` → `LibraryDatabase::save(books, readers, loans, reservations, kinds)`。
预约按主键 upsert（状态变化才能落库），内存里被移除的预约才会物理删除，取消的预约保留作历史。

## 七、测试

```powershell
cmake --build build --target team2_circulation_test team2_borrow_page_test
ctest --test-dir build -R team2 --output-on-failure
```

`team2_circulation_test` 覆盖：借书成功扣库存、6 类拒绝（读者不存在/黑名单/停用/图书不存在/下架/无库存）、
重复借阅、还书恢复库存并晋升预约、续借顺延与上限、逾期禁续、有预约禁续、逾期天数与罚金、
预约前置条件与去重、取消预约后队列补位、借书履约预约、筛选与排序、规则来自系统设置、借出/逾期计数。

`team2_borrow_page_test`（`QT_QPA_PLATFORM=offscreen`）覆盖：逾期行排在最前、读者视图隐藏读者下拉并只显示本人记录、
预约页只列借空图书、借书成功后发出信号并刷新表格、失败时不发信号、未来 7 天到期筛选、个人统计、已归还阅读历史和归还后历史自动更新。

## 八、已知限制

1. `Ready`（待取书）没有做超时失效，读者一直不来取时会一直保留，需要人工取消；
2. `Ready` 只按“可借空位”晋升，不锁定具体副本：如果其他读者先把书借走，待取书的读者会拿不到书；
3. 罚金只做实时计算，没有落库、也没有“缴费”流程；
4. `LibraryDatabase::save()` 整体没有事务，预约是最后一段写入，极端情况下可能只写进去一部分；
5. 借阅记录沿用“读者 + 图书 + 借书日期”定位，同一读者同一天两次借同一本书会被合并成一条。

## 九、截图

> 提交前替换为实际截图。

- `docs/screenshots/team2_borrow_page.png`：借阅记录页（馆员登录）
- `docs/screenshots/team2_reservation_queue.png`：预约队列页

## 十、交接说明

- 新增文件：见第二节；
- 使用的公共接口：`IBorrowService`、`IInformationService`、`Book`、`Loan`、`Reservation`、`Reader`；
- 是否需要新增数据库表：需要，`reservations` 表和 `loans.renew_count` 列，脚本已提供；
- 页面如何打开和测试：「借阅管理」页签，馆员登录可替任意读者办理，读者登录只能办本人；
- 是否修改 `library_api.h`：没有；
- 当前未完成内容和已知问题：见第八节。
