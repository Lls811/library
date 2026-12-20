# 队员 2 模块接入说明（给队长）

> 本文早期接入步骤仅供历史参考。当前借阅、归还、续借和预约已由
> `BorrowService` 调用 `LibraryDatabase` 的单条事务接口；不要再按下文旧示例
> 接入 `MainWindow::saveData()` 或全量 `LibraryDatabase::save()`。
> 当前实现和验证说明见 [`team2_circulation.md`](./team2_circulation.md)。

本分支（`feature/circulation`）在 `main` 的基础上完成队员 2 的借阅业务模块。
下面按"新增 / 改动"列出全部接入点，队长可以直接按顺序核对合并。

> **⚠️ 可能需要手动解冲突的位置**
>
> 本模块改动了 **3 个队长维护的文件**：`include/database/librarydatabase.h`、
> `src/librarydatabase.cpp`、`src/mainwindow*.{h,cpp}`（另有 `include/common/domain.h` 和 `CMakeLists.txt`）。
> 如果 `main` 在这段时间也改过同样的文件，合并时冲突会集中在：
>
> | 文件 | 冲突位置 | 处理原则 |
> |---|---|---|
> | `src/librarydatabase.cpp` | `createSchema()` 建表语句列表、`load()` 的 loans 读取段、`save()` 的 loans 写入段末尾 | 保留 main 的既有内容，把本分支新增的 `reservations` 建表、`renew_count` 补列、预约读写**追加**进去 |
> | `include/database/librarydatabase.h` | `load()` / `save()` 两个函数签名 | 以"多一个 `reservations` 参数"为准，调用点同步改 |
> | `src/mainwindow.cpp` | 构造函数初始化列表、`buildMainPage()` 的 `addPage` 与 `connect` 区、详情页借阅回调 | 保留 main 的页面顺序，用本分支的 `borrowPage` 替换 `loansPage()` |
> | `src/mainwindow.h` | 成员区（`borrowPage`、`reservations`、`borrowService`） | 三处成员都要保留，`borrowService` 必须声明在 `informationService` 之后 |
> | `include/common/domain.h` | `Loan` 结构体末尾、文件末尾新增预约结构 | 两处都是纯追加，保留 main 的字段后追加即可 |
> | `CMakeLists.txt` | `PROJECT_SOURCES` 与 `if(BUILD_TESTING)` 段 | 追加 4 个源文件与 2 个测试目标 |
>
> 如果解冲突时拿不准，直接以本分支（`feature/circulation`）对应文件的整段为准覆盖单个函数/单个代码块，
> 其余部分保留 main。

## 一、新增文件

```
include/team2_circulation/borrowservice.h        # 原来只有 14 行空壳，本次替换为完整服务
include/team2_circulation/borrowpage.h
src/team2_circulation/borrowservice.cpp
src/team2_circulation/borrowpage.cpp
tests/team2_circulation/borrow_service_test.cpp
tests/team2_circulation/borrow_page_test.cpp
sql/team2_circulation.sql
docs/team2_circulation.md
docs/team2_integration.md                        # 本文件
```

## 二、`include/common/domain.h`

```diff
 struct Loan {
     ...
     bool returned = false; //尚未归还
+    int renewCount = 0; //已续借次数（上限来自系统设置）
 };
+
+//预约状态：排队中 -> 待取书 -> 已借出；排队中/待取书都可以取消。
+enum class ReservationState {
+    Waiting = 0, Ready = 1, Fulfilled = 2, Cancelled = 3
+};
+
+struct Reservation {
+    int id = 0;
+    int readerId = 0;
+    int bookId = 0;
+    QDate createdDate;
+    ReservationState state = ReservationState::Waiting;
+    QDate readyDate;
+};
```

`Loan` 的新字段在末尾且带默认值，现有 6 字段聚合初始化不受影响。

## 三、`include/common/library_api.h`

**未修改。** 预约、逾期、查询都作为 `Team2::BorrowService` 的扩展方法提供，
`IBorrowService` 保持四个纯虚函数不变。

## 四、`include/database/librarydatabase.h`

```diff
     bool load(QList<Book> &books, QList<Reader> &readers, QList<Loan> &loans,
+              QList<Reservation> &reservations,
               QList<Library::Kind> &kinds, int &nextBookId, int &nextReaderId);
     bool save(const QList<Book> &books, const QList<Reader> &readers,
-              const QList<Loan> &loans, const QList<Library::Kind> &kinds);
+              const QList<Loan> &loans, const QList<Reservation> &reservations,
+              const QList<Library::Kind> &kinds);
```

## 五、`src/librarydatabase.cpp`

1. 匿名命名空间新增 `reservationStateFromInt()`（状态越界按 `Waiting` 处理）；
2. `createSchema()` 的建表列表：
   - `loans` 建表语句末尾加 `renew_count INT NOT NULL DEFAULT 0`；
   - 新增 `reservations(id, reader_id, book_id, created_date, state, ready_date)` + 两个索引；
   - 图书详情列迁移之后，新增一段 `SHOW COLUMNS FROM loans LIKE 'renew_count'` + `ALTER` 的补列逻辑
     （与图书补列的写法一致，旧库无损）；
3. `load()`：
   - 参数新增 `QList<Reservation> &reservations`；
   - `reservations.clear()` 与其它列表一起清空；
   - loans 查询多读 `renew_count`，聚合初始化多传一个字段；
   - 末尾读取 `SELECT id,reader_id,book_id,created_date,state,ready_date FROM reservations ORDER BY id`；
4. `save()`：
   - 参数新增预约列表；
   - loans 的 `UPDATE` / `INSERT` 补 `renew_count`；
   - 末尾按 `id` upsert 预约，并删除内存中已不存在的预约记录。

## 六、`CMakeLists.txt`

`PROJECT_SOURCES` 追加：

```cmake
        include/team2_circulation/borrowpage.h
        src/team2_circulation/borrowservice.cpp
        src/team2_circulation/borrowpage.cpp
```

> `include/team2_circulation/borrowservice.h` 原本就在列表里，不用重复加。

`if(BUILD_TESTING)` 追加两个测试目标：

```cmake
    add_executable(team2_circulation_test
        tests/team2_circulation/borrow_service_test.cpp
        src/team2_circulation/borrowservice.cpp
    )
    target_include_directories(team2_circulation_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team2_circulation_test PRIVATE Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME team2_circulation_test COMMAND team2_circulation_test)
    set_tests_properties(team2_circulation_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(team2_borrow_page_test
        tests/team2_circulation/borrow_page_test.cpp
        src/team2_circulation/borrowservice.cpp
        src/team2_circulation/borrowpage.cpp
    )
    target_include_directories(team2_borrow_page_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team2_borrow_page_test PRIVATE
        Qt${QT_VERSION_MAJOR}::Test
        Qt${QT_VERSION_MAJOR}::Widgets
    )
    add_test(NAME team2_borrow_page_test COMMAND team2_borrow_page_test)
    set_tests_properties(team2_borrow_page_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
```

## 七、`src/mainwindow.h`

```diff
 #include "include/team1_books/bookspage.h"
+#include "include/team2_circulation/borrowpage.h"

-    void refreshLoans(); void borrowBook(); void returnBook();
+    void refreshLoans();

-    QWidget *readersPage(); QWidget *workersPage(); QWidget *loansPage();
+    QWidget *readersPage(); QWidget *workersPage();

-    Loan *selectedLoan();
-
     ...
-    QLineEdit *borrowReader = nullptr; QLineEdit *borrowBookEdit = nullptr;
+    Library::Team2::BorrowPage *borrowPage = nullptr;
     QList<Book> books; QList<Reader> readers; QList<Loan> loans;
+    QList<Reservation> reservations;
     ...
     Library::Team4::AuditLogService auditLogService;
+    Library::Team2::BorrowService borrowService;
```

注意：`borrowService` 必须声明在 `informationService` 之后，因为它构造时要取后者的地址；
构造函数初始化列表也按声明顺序写，否则会出现 `-Wreorder`。

## 八、`src/mainwindow.cpp`

1. 构造函数初始化列表追加：

```cpp
      statisticsService(books, loans, readers, workers),
      borrowService(books, loans, reservations, readers, &informationService)
```

2. `loadData()` / `saveData()` 补预约参数：

```cpp
    database.load(books, readers, loans, reservations, kinds, nextBookId, nextReaderId);
    database.save(books, readers, loans, reservations, kinds);
```

3. `buildMainPage()` 用新页面替换旧的内联借阅页：

```cpp
    borrowPage = new Library::Team2::BorrowPage(borrowService);
    addPage(QStringLiteral("借阅管理"), borrowPage);
```

4. 页面切换时刷新借阅页（`currentChanged` 回调里）：

```cpp
        if (current == borrowPage) {
            borrowPage->refresh();
        }
```

5. 信号接线（放在 kindPage 的 connect 之后即可）：

```cpp
    connect(borrowPage, &Library::Team2::BorrowPage::loansChanged, this, [this] {
        saveData();
        refreshBooks();
        refreshDashboard();
    });
    connect(borrowPage, &Library::Team2::BorrowPage::reservationsChanged, this, [this] {
        saveData();
    });
    connect(borrowPage, &Library::Team2::BorrowPage::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 5000); });
    connect(borrowPage, &Library::Team2::BorrowPage::auditRequested, this,
            [this](const QString &action, const QString &detail) { audit(action, detail); });
```

6. 详情页的「借阅」回调改成走服务（顺带去掉硬编码 30 天）：

```cpp
        const auto dueDate = QDate::currentDate().addDays(borrowService.rules().loanDays);
        ...
        if (confirmation != QMessageBox::Yes) return;
        const auto result = borrowPage->borrow(readerId, bookId);
        if (!result.ok) {
            error(result.message);
            return;
        }
        statusBar()->showMessage(result.message, 5000);
        catalogPage->refresh();
        detailPage->showBook(bookId);
```

## 九、`src/mainwindow_auth.cpp`

```diff
     detailPage->setBorrowAllowed(readerSession || session.canManageBooks());
     bookManagementPage->setManagementEnabled(session.canManageBooks());
     kindPage->setManagementEnabled(session.canManageBooks());
-    borrowReader->setText(readerSession ? QString::number(session.userId) : QString());
-    borrowReader->setReadOnly(readerSession);
+    borrowPage->setSession(session);
     refreshLoans();
```

## 十、主窗口页面与借阅刷新接入

- 当前页面集成位于 `src/mainwindow.cpp`；旧的 `src/mainwindow_pages.cpp` 已不再存在；
- `mainwindow_circulation.cpp`：原来的 `selectedLoan()`、`borrowBook()`、`returnBook()` 全部删除，
  文件只剩一个刷新函数：

```cpp
void MainWindow::refreshLoans()
{
    if (borrowPage) {
        borrowPage->refresh();
    }
    refreshDashboard();
}
```

借书/还书的审计记录改由页面发出 `auditRequested` 信号，队长只负责转发给 `audit()`。

## 十一、数据库脚本

```bat
mysql -u root -p < sql\team2_circulation.sql
```

脚本可重复执行；不执行也可以，程序启动时 `createSchema()` 会自动补建 `reservations` 表和 `renew_count` 列。
`sql/library_mvp.sql` 也包含借阅与预约表的外键定义；已有数据库由启动迁移补齐缺失约束。

## 十二、构建与验收

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="你的 Qt 路径"
cmake --build build --config Release
ctest --test-dir build -R team2 --output-on-failure
```

手工验收（需要数据库可用）：

1. 馆员登录 → 借阅管理 → 选读者和可借图书 → 借书：库存 -1，表格出现“借阅中”；
2. 还书：库存 +1，状态变“已归还”；
3. 续借：应还日期顺延，续借次数 +1；超过系统设置的次数后提示“已达上限”；
4. 把某本书借到库存 0 → 预约队列里应能看到这本书 → 预约成功并显示名次；
5. 归还那本书 → 预约状态从“排队中”变“待取书”，提示已通知；
6. 系统设置里把借阅期限改成 7 天，再借一本，应还日期应是 7 天后；
7. 读者账号登录：看不到“替谁办理”的下拉框，只能看到自己的记录。

## 十三、已知问题

1. 预约 `Ready` 不自动过期、不锁定具体副本；
2. 罚金只实时计算，未落库；
3. 日常借还、预约、图书/分类修改和读者/馆员账号维护均使用目标记录事务；核心数据版本行目前串行化应用内写入；
4. 借阅记录仍以「读者 + 图书 + 借书日期」定位，同一天重复借同一本书会合并；
5. 截图待补（`docs/screenshots/team2_borrow_page.png`、`team2_reservation_queue.png`）。
