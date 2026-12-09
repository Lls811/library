# 图书与分类管理

图书模块分为浏览和管理两条职责明确的流程：

- `BooksPage` / `BookDetailPage` 面向浏览，支持分类筛选、书名/作者/出版社/ISBN 搜索、封面占位、详情和借阅入口。
- `BookPage` / `BookService` 面向馆员，负责查询、详情编辑、库存校验和下架/恢复；图书元数据仍通过原 `Book` 模型保存。
- `KindPage` / `KindService` 负责分类新增、改名、停用和删除。分类改名会同步更新关联图书。
- 页面通过 `booksChanged` / `kindsChanged` 通知 `MainWindow`，由数据库层统一持久化；页面和服务不直接执行 SQL。
- 已有 `MainWindow` 图书表格 CRUD 已移除，避免与新图书管理页重复。借阅规则仍由原有借还流程负责。

## 图书详情字段

`Book` 保留原有 ID、书名、作者、分类和库存字段，并支持可选出版社、ISBN、出版日期、页数、简介、封面路径、馆藏位置和标签。`archived` 用于区分下架状态。作者和出版社目前仍作为图书文本字段保存；独立作者/出版社实体暂不属于本期。

`LibraryDatabase::createSchema()` 在启动时检查并补齐图书详情列及 `archived` 列，并创建 `kinds` 表。对于旧库，尚未登记的非空图书分类会被迁移为启用分类；旧书默认保持在架。迁移不重建表、不覆盖已有书目字段。分类和下架状态后续均由数据库保存。带有借阅历史的图书不可物理删除，应改为下架。

封面路径可指向本地图片，缺失或无法读取时浏览页面显示本地占位图。管理表单可以维护封面路径、简介、ISBN、出版社、出版日期、页数、位置和标签。

## 验证

```powershell
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

`team1_books_test` 覆盖目录筛选、出版社/ISBN 搜索、空结果、详情字段展示、无库存借阅禁用和图书未找到状态；`team1_book_service_test` 覆盖元数据更新、下架筛选/恢复、分类改名和历史图书保护。
