# 队员 1：图书与分类管理模块说明

> 分支：`feature/books`　　负责目录：`include/team1_books/`、`src/team1_books/`、`tests/team1_books/`
> 对应任务书：三、队员 1：图书与分类管理

## 1. 模块概览

本模块负责图书馆的“书目 + 分类”两部分基础数据：

- 图书的新增、编辑、详情查看、模糊查询、按分类筛选、下架、恢复上架和删除；
- 分类（Kinds）的新增、编辑、停用、启用和删除；
- 图书总量、可借数量的实时统计与展示；
- 为借阅模块（队员 2）提供可借库存，为统计模块（队员 4）提供书目与分类基础数据。

模块只操作公共模型 `Book`、`Kind`（见 `include/common/domain.h`、`include/common/library_api.h`），
不重复定义公共结构体，也不直接编写 SQL —— 持久化仍由队长的 `LibraryDatabase` 完成。

## 2. 功能与实现对照

| 任务书要求 | 实现位置 | 说明 |
| --- | --- | --- |
| 图书新增 | `BookService::addBook` + 图书管理页“新增图书” | 自动分配编号（1001 起），校验书名、分类、总量 |
| 图书编辑 | `BookService::updateBook` + “编辑” | 不能把总量改到小于已借出册数，可借数自动重算 |
| 图书查询和模糊搜索 | `BookService::searchBooks` | 编号 / 书名 / 作者 / 分类联合模糊匹配，忽略大小写 |
| 图书详情展示 | 图书管理页右侧“图书详情”面板 | 显示作者、分类、分类说明、总量、已借出、可借、上下架状态 |
| 图书下架或删除 | `archiveBook` / `restoreBook` / `removeBook` | 有副本在借时禁止下架和删除；删除前校验未归还借阅 |
| 分类新增、编辑和停用 | `KindService::saveKind` / `disableKind` / `enableKind` | 编码、名称不区分大小写唯一；改名会同步更新图书分类 |
| 按分类筛选图书 | 图书管理页分类下拉框 + `BookQuery::kindName` | 下拉框同时兼容历史数据中“未登记”的分类 |
| 图书总量和可借数量展示 | `BookService::summary` + 页面底部汇总标签 | 统计在架品种/册数/可借册数，并单列已下架品种 |
| 至少 3 个测试用例 | `tests/team1_books/book_service_test.cpp` | 共 6 个测试用例，见第 7 节 |

## 3. 文件清单

| 文件 | 作用 |
| --- | --- |
| `include/team1_books/bookservice.h` | `BookQuery`、`StockSummary`、`BookService`、`KindService` 声明 |
| `src/team1_books/bookservice.cpp` | 图书业务：校验、增删改查、下架/恢复、库存汇总 |
| `src/team1_books/kindservice.cpp` | 分类业务：唯一性校验、改名级联、停用/启用/删除 |
| `include/team1_books/bookpage.h` | 图书管理页面 `BookPage` 声明 |
| `src/team1_books/bookpage.cpp` | 图书管理页面实现（工具栏、表格、详情面板、编辑对话框） |
| `include/team1_books/kindpage.h` | 分类管理页面 `KindPage` 声明 |
| `src/team1_books/kindpage.cpp` | 分类管理页面实现（表单 + 表格） |
| `sql/team1_books.sql` | `kinds`、`books`、`book_copies` 建表 SQL + 测试数据 + 验收查询 |
| `sql/team1_books_upgrade.sql` | 旧库升级：给已有 `books` 表补 `archived` 字段 |
| `tests/team1_books/book_service_test.cpp` | 6 个 QtTest 测试用例 |
| `docs/team1_books.md` | 本文档：模块说明、数据库、页面、测试 |
| `docs/team1_integration.md` | 给队长的集成说明（公共模型改动、CMake、MainWindow、数据库层） |
| `docs/screenshots/*.png` | 图书管理页、分类管理页界面效果图 |

## 4. 设计说明

### 4.1 分层与数据流

```
BookPage / KindPage（界面、输入、确认框）
        │  调用
        ▼
BookService / KindService（业务规则校验、修改内存列表）
        │  读写
        ▼
QList<Book> / QList<Kind>（MainWindow 持有，与借阅模块共享同一份库存）
        │  保存
        ▼
LibraryDatabase（队长维护，统一写 MySQL）
```

- 页面不直接改 `books` / `kinds`，所有规则集中在服务层，便于单元测试；
- 服务修改数据后由页面发出 `booksChanged()` / `kindsChanged()` 信号，队长在槽里调用
  `saveData()`，避免每个按钮都写一遍持久化代码；
- 该数据流与队员 3 的 `UserService` / `WorkerService` 完全一致，方便队长统一集成。

### 4.2 库存规则

- `Book.available = Book.total - 已借出册数`，任何编辑都不能破坏这个等式；
- 新增图书时 `available = total`；
- 编辑图书时先把“已借出册数”锁定，再把 `available` 重算为 `total - 已借出`，
  因此把总量从 5 改成 6 时，可借数只会从 2 变成 3，不会把借出的书“变回来”；
- 汇总只统计未下架图书：`在架品种 / 在架总册数 / 可借册数 / 已下架品种`。

### 4.3 下架与删除

| 操作 | 规则 | 数据变化 |
| --- | --- | --- |
| 下架 `archiveBook` | 有未归还副本时拒绝 | `archived = true`，记录保留 |
| 恢复上架 `restoreBook` | 已下架才能恢复 | `archived = false` |
| 删除 `removeBook` | 有未归还副本时拒绝；页面还会通过 `setActiveLoanChecker` 再查一次借阅记录 | 从书目列表移除 |

下架是“逻辑删除”：普通查询、读者端检索、借阅页面都不再显示该图书，但已经产生的借阅历史仍然可以正常显示书名。
删除是不可恢复的物理删除，只建议用于录入错误的图书（例如重复录入、从未借出）。

> 说明：`Book.archived` 是本次为“下架”新增的公共字段，改动只有一行且带默认值，
> 原有 `Book` 聚合初始化写法仍可编译，详见 `docs/team1_integration.md`。

### 4.4 分类与图书的关联

- `books.category` 保存 **分类名称**，与 `kinds.name` 对应；
- 分类改名时 `KindService::saveKind` 会级联把图书的 `category` 改成新名称，避免出现
  “图书分类还在，分类表里却找不到”的脏数据；
- `books.category` 不设外键：队长现有演示数据里的“计算机”“文学”是自由文本，
  页面会把 kinds 表中没有的分类标记为“未登记”，仍然可以筛选、编辑；
- 停用分类后：已有图书照常显示和查询，但新增图书时不能选择该分类（服务层会拒绝）。

### 4.5 权限与删除保护

- `BookPage::setManagementEnabled(bool)`、`KindPage::setManagementEnabled(bool)`：
  读者登录时由队长传入 `session.canManageBooks()`，只保留查询、筛选和详情；
- `BookPage::setActiveLoanChecker(std::function<bool(int)>)`：队长把“是否存在未归还借阅”
  注入页面，删除图书前会先检查借阅记录，服务层再检查库存，形成两道保护。

## 5. 数据库设计

### 5.1 `kinds`（分类）

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `id` | INT PK AUTO_INCREMENT | 分类编号，C++ 侧由 `KindService::nextKindId()` 分配 |
| `code` | VARCHAR(40) UNIQUE | 分类编码，如 `CS`、`LIT` |
| `name` | VARCHAR(80) UNIQUE | 分类名称，与 `books.category` 对应 |
| `description` | VARCHAR(255) | 分类说明，显示在图书详情里 |
| `enabled` | TINYINT | 1 启用，0 停用 |
| `created_at` / `updated_at` | DATETIME | 审计时间 |

### 5.2 `books`（图书）

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `id` | INT PK | 图书编号，示例从 1001 开始 |
| `title` | VARCHAR(200) NOT NULL | 书名 |
| `author` | VARCHAR(100) | 作者 |
| `category` | VARCHAR(100) | 分类名称，逻辑关联 `kinds.name` |
| `total` | INT | 馆藏总册数 |
| `available` | INT | 当前可借册数 |
| `archived` | TINYINT | **本次新增**：1 已下架，0 在架 |
| `created_at` / `updated_at` | DATETIME | 审计时间 |

字段 `id / title / author / category / total / available` 与队长现有
`LibraryDatabase::load()` / `save()` 的 SQL 完全一致，`archived` 是新增列；
此外 `CHECK (total >= 0 AND available >= 0 AND available <= total)` 防止库存出现负数。

### 5.3 `book_copies`（可选：实体副本）

任务书写的是“book_copies（如采用实体副本设计）”。本项目主链路采用
**汇总库存**设计（`books.total / available`），因此 `book_copies` 作为可选的扩展表提供：

- 每册一行：`book_id + copy_no` 唯一，`barcode` 为馆内条码；
- 状态枚举：`available`（在馆）、`borrowed`（借出）、`lost`（遗失）、`retired`（注销）；
- 提供 `v_book_stock` 视图和一致性核对 SQL（`9.5`），方便核对汇总数与副本数；
- 文件末尾还给出了“以副本表为准”时使用的三个触发器，默认注释掉：
  当前 Qt 客户端直接维护 `books.total / available`，两套写入同时开启会重复计数。

后续如果要做“按册借还 / 条码扫描”，把借还逻辑改为更新 `book_copies.status`，
再启用触发器即可，`books` 汇总字段和现有页面不需要改动。

### 5.4 测试数据

分类 6 个：计算机(CS)、文学(LIT)、历史(HIS)、科学(SCI)、艺术(ART)、经济(ECO，已停用)。

| 编号 | 书名 | 作者 | 分类 | 总量 | 可借 | 状态 |
| --- | --- | --- | --- | --- | --- | --- |
| 1001 | 软件工程导论 | 张海藩 | 计算机 | 10 | 8 | 在架 |
| 1002 | C++ Primer | Stanley Lippman | 计算机 | 6 | 4 | 在架 |
| 1003 | 百年孤独 | 加西亚·马尔克斯 | 文学 | 5 | 5 | 在架 |
| 1004 | 人类简史 | 尤瓦尔·赫拉利 | 历史 | 4 | 2 | 在架 |
| 1005 | 时间简史 | 史蒂芬·霍金 | 科学 | 3 | 3 | 在架 |
| 1006 | 经济学原理 | 曼昆 | 经济 | 2 | 0 | 在架（全部借出） |
| 1007 | 艺术的故事 | 贡布里希 | 艺术 | 2 | 2 | **已下架** |

数据覆盖了：模糊搜索（“工程”“Primer”）、按分类筛选、只看可借、全部借出、已下架等页面状态。

### 5.5 执行与升级

```bash
# 全新数据库（或还没有 books 表时）
mysql -uroot -p < sql/team1_books.sql

# 数据库里已经有旧版 books 表（没有 archived 列）时
mysql -uroot -p library_mvp < sql/team1_books_upgrade.sql
```

执行 `SHOW COLUMNS FROM books LIKE 'archived';` 可以确认字段是否已经存在。

### 5.6 验收查询

`sql/team1_books.sql` 第 9 节内置了 5 条验收 SQL：

1. 在架品种 / 总册数 / 可借册数 / 已借出册数；
2. 按分类筛选（计算机）；
3. 书名、作者、分类、编号的模糊搜索；
4. 每个分类下的图书品种与册数；
5. `books` 汇总与 `book_copies` 副本数的一致性核对（结果为空即一致）。

## 6. 页面说明

### 6.1 图书管理页 `BookPage`

界面分为四块：

1. **搜索栏**：关键字输入框、分类下拉框、“仅显示可借”“显示已下架”复选框、查询/刷新按钮；
2. **操作栏**：左侧显示库存汇总，右侧是新增图书、编辑、下架、恢复上架、删除按钮；
3. **图书表格**：编号、书名、作者、分类、总量、可借、状态；已下架的行显示为灰色；
4. **图书详情**：选中行后显示书名、作者、分类（含停用标记）、分类说明、库存和状态。

常用操作：

| 操作 | 步骤 |
| --- | --- |
| 新增图书 | 点击“新增图书” → 填写书名、作者、选择分类、设置总量 → 保存（编号自动分配） |
| 编辑图书 | 选中一行 → “编辑”或双击该行 → 修改后保存；总量不能小于已借出册数 |
| 查询 | 输入关键字后回车或点“查询”；关键字同时匹配编号、书名、作者、分类 |
| 按分类筛选 | 在分类下拉框选择分类；停用分类会显示“（已停用）”，历史分类显示“（未登记）” |
| 查看详情 | 单击表格行，右侧详情面板同步更新 |
| 下架 / 恢复 | 选中图书 → “下架” / “恢复上架”；有副本在借时会被拒绝 |
| 删除 | 选中图书 → “删除” → 确认；仍有未归还借阅时会被拒绝 |

### 6.2 分类管理页 `KindPage`

1. **分类信息表单**：编码、名称、说明，加“保存分类”“新建分类”按钮；
2. **分类表格**：编码、名称、说明、图书数、状态；图书数是该分类下未下架图书的品种数；
3. **底部操作**：停用、启用、删除，以及“共 N 个分类，其中启用 M 个”的汇总。

常用操作：

| 操作 | 步骤 |
| --- | --- |
| 新增分类 | 点“新建分类”清空表单 → 填写编码、名称、说明 → “保存分类”（编号自动分配） |
| 编辑分类 | 单击表格行载入表单 → 修改 → “保存分类”；改名会同步更新图书分类 |
| 停用 / 启用 | 选中分类 → “停用” / “启用”；停用后不能再用该分类新增图书 |
| 删除分类 | 只有分类下没有在架图书时才能删除，否则提示先移动或下架图书 |

### 6.3 界面效果图

| 图书管理页 | 分类管理页 |
| --- | --- |
| ![图书管理页](screenshots/book_page.png) | ![分类管理页](screenshots/kind_page.png) |

> 说明：截图按 C++ 页面的同一套布局、文字和测试数据渲染，用于提交文档预览。
> 在自己机器上编译运行后，可直接用真实窗口截图替换同名文件，页面效果一致。

## 7. 测试

### 7.1 测试用例

`tests/team1_books/book_service_test.cpp` 共 6 个用例：

| # | 用例 | 覆盖点 |
| --- | --- | --- |
| 1 | `addsBookWithGeneratedIdAndRejectsInvalidInput` | 自动编号 1001、去空格、可借=总量；空书名/不存在分类/总量 0/重复编号全部拒绝 |
| 2 | `updatesBookWithoutLosingBorrowedCopies` | 总量 5、在借 3 时，改成 2 被拒绝；改成 6 后 `available=3`；编辑不存在的图书失败 |
| 3 | `searchesByKeywordKindAndAvailability` | 书名/分类/作者/编号模糊搜索、大小写与空格、按分类筛选、“仅显示可借”筛选 |
| 4 | `archivesRestoresAndDeletesBooksSafely` | 下架后普通查询不显示、含下架查询可见；在借时禁止下架和删除；无在借时删除成功 |
| 5 | `managesKindsUniquelyAndCascadesRename` | 编码/名称大小写唯一、新增自动编号、改名级联更新图书、停用后不可新增图书、有图书时禁止删除分类 |
| 6 | `summarizesStockOfActiveBooksOnly` | 汇总只统计在架图书：品种、总册、可借、已下架品种、已借出 |

其中“图书下架/删除保护”“分类改名级联”和“库存汇总”是本模块最容易出错的三个点，均单独覆盖。

### 7.2 运行方式

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH="<Qt 安装路径>"
cmake --build build --target team1_books_test
ctest --test-dir build -R team1_books --output-on-failure
```

也可以直接运行可执行文件查看每个用例的耗时：

```bash
./build/team1_books_test
```

## 8. 已知问题与后续计划

1. **数据库持久化依赖队长层**：本轮服务层只操作内存列表，`kinds` 表与 `books.archived`
   的读写需要在 `LibraryDatabase` 中增加 `loadKinds` / `saveKinds` 以及 `archived` 字段，
   现成代码见 `docs/team1_integration.md`；
2. **实体副本表暂未参与借还**：`book_copies` 与 `v_book_stock` 已建好，但借还仍按
   `books.available` 汇总数处理，后续做条码/按册借还时再切换；
3. **书名/作者没有做重复校验**：同一本书允许录入多次（例如不同版本），如需要可按
   `title + author` 做唯一性提示；
4. **没有分页**：数据量大时表格一次性加载，后续可加分页或 `LIMIT` 查询；
5. **本模块在无 Qt 编译环境的机器上完成**，代码按 Qt 5.15 / Qt 6 双版本兼容写法编写，
   合并后请先运行一次 `cmake --build` 和 `ctest`，确认本机 Qt 版本下的编译与测试结果。

## 9. 交接清单

- 新增文件：见第 3 节（3 个头文件、4 个 cpp、2 个 SQL、1 个测试、2 篇文档）；
- 使用的公共接口：`IBookService`、`IKindService`、`Book`、`Kind`、`OperationResult`；
- 公共模型改动：`Book` 新增 `archived` 字段（带默认值，向后兼容）；
- 数据库改动：新增 `kinds`、`book_copies` 表；`books` 新增 `archived` 列；
- 是否修改 `library_api.h`：**没有**；
- 页面打开方式：队长在 `mainwindow.cpp` 中 `addTab(new BookPage(bookService, kindService), "图书管理")`
  和 `addTab(new KindPage(kindService), "分类管理")`，详见集成文档；
- 当前未完成内容：见第 8 节。
