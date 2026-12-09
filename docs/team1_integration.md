# 队员 1 模块集成说明（给队长）

本文档说明如何把 `feature/books` 分支接入主程序。改动分四层，建议按顺序合并：

1. 公共模型 `include/common/domain.h`：`Book` 增加 `archived` 字段；
2. `CMakeLists.txt`：加入 4 个 cpp、3 个头文件和 1 个测试目标；
3. `mainwindow.h` / `mainwindow.cpp`：用 `BookPage` / `KindPage` 替换原来的图书页；
4. `include/database/librarydatabase.h` / `src/librarydatabase.cpp`：持久化 `kinds` 表和 `books.archived`。

> 交付包里的 `CMakeLists.txt` 已经是改好的完整版本，第 2 步可以直接覆盖；
> 其余三步是“在队长文件里加几行”，下面给出可直接粘贴的代码。

---

## 1. 公共模型：`Book.archived`

`include/common/domain.h`：

```diff
 struct Book {
     int id = 0;
     QString title;
     QString author;
     QString category;
     int total = 0;
     int available = 0;
+    bool archived = false; //是否已下架：下架后不再出现在普通查询和借阅列表中
 };
```

影响面：

- 字段在末尾且带默认值，`books={{1001,"软件工程导论","张海藩","计算机",10,8}}` 这类
  6 字段的聚合初始化仍然合法，`src/mainwindow.cpp` 的 `seedData()` 不需要改；
- 其它模块不需要关心该字段，只有图书页面和借阅的“可借”判断会用到。

---

## 2. CMakeLists.txt

需要新增的文件：

```cmake
        include/team1_books/bookpage.h
        include/team1_books/kindpage.h
        ...
        src/team1_books/bookservice.cpp
        src/team1_books/kindservice.cpp
        src/team1_books/bookpage.cpp
        src/team1_books/kindpage.cpp
```

测试目标（放在 `if(BUILD_TESTING)` 里）：

```cmake
    add_executable(team1_books_test
        tests/team1_books/book_service_test.cpp
        src/team1_books/bookservice.cpp
        src/team1_books/kindservice.cpp
    )
    target_include_directories(team1_books_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team1_books_test PRIVATE Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME team1_books_test COMMAND team1_books_test)
```

完整改好的文件见交付包的 `CMakeLists.txt`（同时保留原来的 team3 测试目标）。

---

## 3. mainwindow.h

```cpp
#include "include/team1_books/bookpage.h"
#include "include/team1_books/kindpage.h"

// private 成员（放在 books / workers 后面）
    QList<Library::Kind> kinds;
    Library::Team1::BookService bookService;
    Library::Team1::KindService kindService;
    Library::Team1::BookPage *bookPage = nullptr;
    Library::Team1::KindPage *kindPage = nullptr;
```

构造函数初始化列表（成员声明顺序要和初始化顺序一致，否则会有 `-Wreorder` 警告）：

```cpp
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , bookService(books, kinds)
    , kindService(kinds, books)
    , userService(readers, workers)
    , workerService(workers, readers)
{
    // ...
    seedData();
    seedKinds();      // 见第 5 节，数据库不可用时也有分类可选
    loadData();
    seedAccounts();
    saveData();
    buildLoginPage();
}
```

---

## 4. mainwindow.cpp

### 4.1 用新页面替换旧图书页

```cpp
void MainWindow::buildMainPage()
{
    // ...（保持原有的顶部栏代码不变）

    mainTabs = new QTabWidget;
    bookPage = new Library::Team1::BookPage(bookService, kindService);
    kindPage = new Library::Team1::KindPage(kindService);

    mainTabs->addTab(bookPage,  "图书管理");   // 0
    mainTabs->addTab(kindPage,  "分类管理");   // 1
    mainTabs->addTab(readersPage(), "读者管理"); // 2
    mainTabs->addTab(loansPage(),   "借还管理"); // 3
    mainTabs->addTab(workersPage(), "馆员管理"); // 4
    v->addWidget(mainTabs);

    // 删除图书前，页面会先问这里“还有没有未归还的借阅”
    bookPage->setActiveLoanChecker([this](int bookId) {
        return std::any_of(loans.cbegin(), loans.cend(), [bookId](const Loan &loan) {
            return loan.bookId == bookId && !loan.returned;
        });
    });

    // 图书/分类被修改后：持久化 + 刷新借阅页里的书名
    connect(bookPage, &Library::Team1::BookPage::booksChanged, this, [this] {
        saveData();
        refreshLoans();
    });
    connect(bookPage, &Library::Team1::BookPage::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 5000); });

    // 分类改名/新增/停用后，图书页的分类下拉框要同步
    connect(kindPage, &Library::Team1::KindPage::kindsChanged, bookPage,
            &Library::Team1::BookPage::refreshKinds);
    connect(kindPage, &Library::Team1::KindPage::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 5000); });

    // ...（以下保持不变）
}
```

### 4.2 登录后同步权限

`login()` 中原来的 `bookWriteControls` 循环和 tab 下标需要改成：

```cpp
    // tabs：0 图书管理、1 分类管理、2 读者管理、3 借还管理、4 馆员管理
    mainTabs->setTabEnabled(0, true);
    mainTabs->setTabEnabled(1, session.canManageBooks());        // 分类管理
    mainTabs->setTabEnabled(2, session.canManageReaders());
    mainTabs->setTabEnabled(3, session.role != Library::WorkerRole::Statistician);
    mainTabs->setTabEnabled(4, session.canManageWorkers());

    if (bookPage) bookPage->setManagementEnabled(session.canManageBooks());
    if (kindPage) kindPage->setManagementEnabled(session.canManageBooks());
```

删除原来的：

```cpp
    const bool readerSession = session.role == Library::WorkerRole::Reader;
    for (auto *control : bookWriteControls) {
        control->setEnabled(session.canManageBooks());
    }
```

### 4.3 借书/还书后刷新图书页

`borrowBook()` 和 `returnBook()` 末尾：

```cpp
    saveData();
    bookPage->refresh();   // 原来的 refreshBooks()
    refreshLoans();
```

另外借书前建议加一条下架校验：

```cpp
    if (!book) { error("图书不存在。"); return; }
    if (book->archived) { error("该图书已下架，不能借阅。"); return; }
    if (book->available <= 0) { error("图书暂无库存。"); return; }
```

### 4.4 删除旧的图书页代码（可选，但建议）

以下成员/函数被 `BookPage` 取代，可以从 `mainwindow.h/.cpp` 删除，避免两份图书界面：

- `booksPage()`、`refreshBooks()`、`addBook()`、`editBook()`、`deleteBook()`、`selectedBook()`；
- 成员 `bookTable`、`bookSearch`、`bookWriteControls`，以及 `bookTable` / `bookSearch` 在
  `mainwindow.cpp` 里的所有使用点。

保留 `bookTitle(int)`（借阅页显示书名用）。

---

## 5. 数据库层：`kinds` 与 `archived`

### 5.1 `createSchema()` 里的建表语句

`books` 的建表加一列 `archived`（新库直接生效；已有旧库请先执行
`sql/team1_books_upgrade.sql`），并新增 `kinds` 表：

```cpp
        "CREATE TABLE IF NOT EXISTS books ("
        "id INT PRIMARY KEY, title VARCHAR(200) NOT NULL, author VARCHAR(100), "
        "category VARCHAR(100), total INT NOT NULL, available INT NOT NULL, "
        "archived TINYINT NOT NULL DEFAULT 0)",
        "CREATE TABLE IF NOT EXISTS kinds ("
        "id INT PRIMARY KEY AUTO_INCREMENT, code VARCHAR(40) NOT NULL UNIQUE, "
        "name VARCHAR(80) NOT NULL UNIQUE, description VARCHAR(255) NOT NULL DEFAULT '', "
        "enabled TINYINT NOT NULL DEFAULT 1)",
```

### 5.2 `librarydatabase.h`

```cpp
    bool loadKinds(QList<Library::Kind> &kinds);
    bool saveKinds(const QList<Library::Kind> &kinds);
```

### 5.3 `load()`：读出 archived

```cpp
    if (!query.exec("SELECT id,title,author,category,total,available,archived "
                    "FROM books ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }
    // ...
    while (query.next()) {
        books.append({query.value(0).toInt(), query.value(1).toString(),
                      query.value(2).toString(), query.value(3).toString(),
                      query.value(4).toInt(), query.value(5).toInt(),
                      query.value(6).toBool()});
        nextBookId = qMax(nextBookId, query.value(0).toInt() + 1);
    }
```

### 5.4 `save()`：写回 archived

```cpp
    query.prepare("INSERT INTO books(id,title,author,category,total,available,archived) "
                  "VALUES(?,?,?,?,?,?,?) ON DUPLICATE KEY UPDATE "
                  "title=VALUES(title),author=VALUES(author),category=VALUES(category),"
                  "total=VALUES(total),available=VALUES(available),"
                  "archived=VALUES(archived)");
    for (const auto &book : books) {
        query.addBindValue(book.id); query.addBindValue(book.title);
        query.addBindValue(book.author); query.addBindValue(book.category);
        query.addBindValue(book.total); query.addBindValue(book.available);
        query.addBindValue(book.archived);
        // ...
    }
```

### 5.5 `loadKinds()` / `saveKinds()` 实现

```cpp
bool LibraryDatabase::loadKinds(QList<Library::Kind> &kinds)
{
    if (!ready) return false;

    QSqlQuery query(*database);
    if (!query.exec("SELECT id,code,name,description,enabled FROM kinds ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }

    kinds.clear();
    while (query.next()) {
        Library::Kind kind;
        kind.id = query.value(0).toInt();
        kind.code = query.value(1).toString();
        kind.name = query.value(2).toString();
        kind.description = query.value(3).toString();
        kind.enabled = query.value(4).toBool();
        kinds.append(kind);
    }
    return true;
}

bool LibraryDatabase::saveKinds(const QList<Library::Kind> &kinds)
{
    if (!ready) return true;

    QSqlQuery query(*database);
    query.prepare("INSERT INTO kinds(id,code,name,description,enabled) VALUES(?,?,?,?,?) "
                  "ON DUPLICATE KEY UPDATE code=VALUES(code),name=VALUES(name),"
                  "description=VALUES(description),enabled=VALUES(enabled)");
    for (const auto &kind : kinds) {
        query.addBindValue(kind.id);
        query.addBindValue(kind.code);
        query.addBindValue(kind.name);
        query.addBindValue(kind.description);
        query.addBindValue(kind.enabled);
        if (!query.exec()) {
            setError(query.lastError().text());
            return false;
        }
        query.finish();
    }

    // 页面删除分类后同步删除数据库行
    if (kinds.isEmpty()) {
        return execute("DELETE FROM kinds");
    }
    QStringList ids;
    for (const auto &kind : kinds) {
        ids.append(QString::number(kind.id));
    }
    return execute("DELETE FROM kinds WHERE id NOT IN (" + ids.join(',') + ")");
}
```

> `Kind` 需要在 `librarydatabase.cpp` 里可见，头文件已经 `#include "../common/library_api.h"`，不用额外包含。

### 5.6 主窗口的读写接入

```cpp
void MainWindow::loadData()
{
    // ...
    if (!database.load(books, readers, loans, nextBookId, nextReaderId)) { /*...*/ }
    if (!database.loadKinds(kinds)) {
        statusBar()->showMessage("分类加载失败：" + database.lastError(), 10000);
    }
    // ...
}

void MainWindow::saveData()
{
    if (!database.isReady()) { /*...*/ return; }
    if (!database.save(books, readers, loans)
        || !database.saveUserAccounts(readers, workers)
        || !database.saveKinds(kinds)) {
        statusBar()->showMessage("数据保存失败：" + database.lastError(), 10000);
    }
}
```

### 5.7 演示分类（数据库不可用时的兜底）

```cpp
void MainWindow::seedKinds()
{
    if (!kinds.isEmpty()) return;
    kinds = {
        {1, "CS",  "计算机", "计算机、软件工程与信息技术", true},
        {2, "LIT", "文学",   "小说、散文、诗歌",           true},
        {3, "HIS", "历史",   "历史、考古与人物传记",       true},
        {4, "SCI", "科学",   "自然科学与科普读物",         true},
        {5, "ART", "艺术",   "艺术、设计与音乐",           true},
        {6, "ECO", "经济",   "经济、金融与管理",           false}
    };
}
```

> 如果不同步第 5 节的数据库改动，`kinds` 只存在于内存（重启后回到演示数据），
> `books.archived` 也不会写库（重启后所有图书恢复为在架）。功能演示不受影响，
> 但不算完整持久化。

---

## 6. 合并后自检清单

- [ ] `cmake -S . -B build` 配置通过，`BookPage` / `KindPage` 的 `Q_OBJECT` 能被 AUTOMOC 处理；
- [ ] `cmake --build build` 无错误；
- [ ] `ctest --test-dir build -R team1_books --output-on-failure` 6 个用例全部通过；
- [ ] 用 `admin/admin` 登录：图书管理页可以新增、编辑、下架、恢复、删除；
- [ ] “分类管理”改名后，图书表格和筛选下拉框同步变化；
- [ ] 用 `reader/123456` 登录：图书页只读（写按钮灰掉），分类管理页被禁用；
- [ ] 借出一本书后，该书“下架”和“删除”被拒绝，归还后可以操作；
- [ ] 重启程序后，新增图书、下架状态、分类修改仍然存在（说明数据库层已接通）。

## 7. 分支与提交

```bash
git checkout -b feature/books
git add include/team1_books include/common/domain.h src/team1_books tests/team1_books sql docs CMakeLists.txt
git commit -m "feat(books): add book and kind management module"
git push origin feature/books
```
