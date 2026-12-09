# 队员 4 模块接入说明（统计 / 系统设置 / 公告 / 操作日志）

本目录是 team4 的完整实现，已经包含统计看板、系统设置、公告管理、操作日志四个页面。
下面的改动就是 `repo_patch/` 里已经替你改好的内容，队长合并时照做即可。

## 一、文件

```
include/team4_statistics/
  statisticsservice.h      # 统计服务（替换原来的空壳）
  informationservice.h     # 系统设置服务
  statisticspage.h         # 统计看板 + 自绘趋势图
  settingspage.h           # 系统设置页
  noticespage.h            # 公告管理 + NoticeService
  auditpage.h              # 操作日志 + AuditLogService

src/team4_statistics/
  statisticsservice.cpp
  informationservice.cpp
  statisticspage.cpp
  settingspage.cpp
  noticespage.cpp
  auditpage.cpp

tests/team4_statistics/statistics_test.cpp
sql/team4_statistics.sql
docs/team4_statistics.md
```

## 二、CMakeLists.txt

`PROJECT_SOURCES` 追加：

```cmake
        include/team4_statistics/informationservice.h
        include/team4_statistics/statisticspage.h
        include/team4_statistics/settingspage.h
        include/team4_statistics/noticespage.h
        include/team4_statistics/auditpage.h
        src/team4_statistics/statisticsservice.cpp
        src/team4_statistics/informationservice.cpp
        src/team4_statistics/statisticspage.cpp
        src/team4_statistics/settingspage.cpp
        src/team4_statistics/noticespage.cpp
        src/team4_statistics/auditpage.cpp
```

`if(BUILD_TESTING)` 追加：

```cmake
    add_executable(team4_statistics_test
        tests/team4_statistics/statistics_test.cpp
        src/team4_statistics/statisticsservice.cpp
    )
    target_include_directories(team4_statistics_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(team4_statistics_test PRIVATE Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME team4_statistics_test COMMAND team4_statistics_test)
```

## 三、mainwindow.h

include 区：

```cpp
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/informationservice.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/statisticsservice.h"
```

成员（放在 `books / loans / readers / workers` 之后）：

```cpp
    Library::Team4::StatisticsService statisticsService;
    Library::Team4::InformationService informationService;
    Library::Team4::NoticeService noticeService;
    Library::Team4::AuditLogService auditLogService;
```

私有方法：

```cpp
    void audit(const QString &action, const QString &detail = {});
```

## 四、mainwindow.cpp

1）include：

```cpp
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/settingspage.h"
#include "include/team4_statistics/statisticspage.h"
```

2）构造函数初始化列表：

```cpp
    : QMainWindow(parent), userService(readers, workers), workerService(workers, readers),
      statisticsService(books, loans, readers, workers)
```

3）`buildMainPage()` 使用侧边导航与 `QStackedWidget` 管理主页面。统计、设置、公告和日志仍作为独立 QWidget 页面加入页面栈；切换页面时刷新动态内容：

```cpp
    addPage(QStringLiteral("统计看板"),
            new Library::Team4::StatisticsPage(&statisticsService));
    addPage(QStringLiteral("系统设置"),
            new Library::Team4::SettingsPage(&informationService));
    addPage(QStringLiteral("公告管理"),
            new Library::Team4::NoticesPage(&noticeService));
    addPage(QStringLiteral("操作日志"),
            new Library::Team4::AuditPage(&auditLogService));

    connect(mainContent, &QStackedWidget::currentChanged, this, [this](int) {
        if (auto *page = qobject_cast<Library::Team4::StatisticsPage *>(
                mainContent->currentWidget())) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::NoticesPage *>(
                mainContent->currentWidget())) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::AuditPage *>(
                mainContent->currentWidget())) {
            page->refresh();
        }
    });
```

4）`login()` 里按页面导航项控制权限（以下索引对应当前侧边栏页面顺序，角色可见范围应与 `Session` 权限保持一致）：

```cpp
    navigation->item(3)->setHidden(
        session.role == Library::WorkerRole::Statistician);
    navigation->item(4)->setHidden(!session.canManageReaders());
    navigation->item(5)->setHidden(!session.canManageWorkers());
    navigation->item(6)->setHidden(!session.canViewStatistics());
    navigation->item(7)->setHidden(!session.canManageWorkers());
    navigation->item(8)->setHidden(!session.canManageWorkers());
    navigation->item(9)->setHidden(!session.canManageWorkers());
```

5）操作日志钩子：

```cpp
// login()：appContext.setSession(session); 之后
    audit(QStringLiteral("登录"), session.username);

// logout()：appContext.logout(); 之前
    audit(QStringLiteral("退出登录"), appContext.session().username);

// addBook()：books.append(...) 之后
    audit(QStringLiteral("新增图书"), title.trimmed());

// borrowBook()：--book->available; 之后
    audit(QStringLiteral("借书"), readerName(readerId) + " -> " + bookTitle(bookId));

// returnBook()：恢复库存之后
    audit(QStringLiteral("还书"), readerName(loan->readerId) + " -> " + bookTitle(loan->bookId));

// 文件末尾新增
void MainWindow::audit(const QString &action, const QString &detail)
{
    auditLogService.record(appContext.session().displayName, action, detail);
}
```

## 五、构建与验证

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH="你的 Qt 路径"
cmake --build build --config Release
ctest --test-dir build -R team4 --output-on-failure
```

先按 [MySQL 初始化说明](./docs/mysql_setup.md) 导入数据库种子数据并配置连接，再用数据库中初始化的 `admin/admin` 登录（首次登录后修改密码）：

1. **统计看板**：7 个数字与图书/借阅数据一致，借书后刷新会变；
2. **系统设置**：改借阅期限保存，重启后仍在；
3. **公告管理**：新增/修改/下架/删除；
4. **操作日志**：能看到登录、借书、还书、新增图书的记录；
5. 用数据库中初始化的 `reader/123456` 登录，确认管理和统计页面按当前角色权限隐藏，首页与图书目录仍可访问；首次登录后修改密码。

## 六、存储说明

系统设置、公告、操作日志都用 `QSettings`（`HKCU\Software\BooksManagementSystem\Library`）持久化，
不依赖数据库改动。若课程要求入库，`sql/team4_statistics.sql` 已建好三张表，
按需把 `InformationService` / `NoticeService` / `AuditLogService` 的 `load()/save()` 换成 SQL 即可。
