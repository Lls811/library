# 队员 4：界面规范与体验改进说明

> 本文记录 team4 上一轮界面规范；后续全项目统一主题已将主色调整为 `#198CA5`（详见 [ui_modernization.md](./ui_modernization.md)），功能口径以当前代码和 [team4_statistics.md](./team4_statistics.md) 为准。

本轮只改**队员 4 负责的四个页面**（统计看板、系统设置、公告管理、操作日志），
不涉及主框架、导航、首页、图书、借还、读者/馆员页面，避免和队长及其他队员冲突。

## 一、落地的改进点

### 1. 统一界面规范（对应建议 1）

新增 `include/team4_statistics/team4style.h`，四个页面共用：

- 主色 `#2563EB`、成功 `#047857`、危险 `#DC2626`；
- 页面背景 `#F7F8FA`、卡片/表格白底、边框 `#E5E7EB`、圆角 6–8px；
- 页面边距 20、模块间距 16；
- 按钮分 `primary` / `secondary` / `danger` 三档，带 hover、pressed、disabled 状态；
- 输入框统一高度、圆角、聚焦边框；
- 表格统一表头、选中行、网格线样式。

页面根节点统一 `objectName = team4Page`，样式只作用于本模块，不会污染其他页面。

### 2. 页面标题与说明（对应建议 2 的“页面标题和简短说明”）

四个页面统一使用「标题 + 一句说明」的页头：

- 统计看板：馆藏、借阅与逾期的整体情况；
- 系统设置：维护图书馆名称、开放时间与借阅规则；
- 公告管理：发布和维护面向读者的通知；
- 操作日志：记录关键操作，最多保留 500 条。

### 3. 表单与校验（对应建议 6 的“表单化、错误就近提示”）

- 系统设置：馆名、时间校验失败时，**错误直接显示在对应字段下方**，并聚焦该字段；
- 公告管理：标题为空时在标题输入框下方提示，不再只弹笼统对话框；
- 公告的删除增加二次确认，并说明“删除后读者端不再显示”。

### 4. 反馈与空状态（对应建议 7）

- 统计看板：无借阅记录时显示“暂无借阅记录，借出图书后这里会自动统计”，并隐藏空表格；
- 公告管理：无公告时显示引导文案，隐藏空表格；
- 操作日志：无记录时区分“还没有记录”和“没有匹配筛选条件”，提示可清除筛选；
- 系统设置保存成功/失败使用统一的状态条（绿色/红色）；
- 操作日志新增「清除筛选」按钮，筛选为空时自动隐藏。

## 二、没有改的部分（属于其他成员职责）

- 主框架、侧栏导航、角色入口分组（队长）；
- 首页工作台（队长/首页负责人）；
- 图书查找、图书详情（队员 1）；
- 借还办理流程（队员 2）；
- 读者/馆员管理页面（队员 3）。

这些建议可以按同样的规范继续推进，`team4style.h` 里的颜色、按钮、表单规则可以直接复用。

## 三、文件变更

新增：

- `include/team4_statistics/team4style.h`

修改：

- `include/team4_statistics/statisticspage.h`、`src/team4_statistics/statisticspage.cpp`
- `include/team4_statistics/settingspage.h`、`src/team4_statistics/settingspage.cpp`
- `include/team4_statistics/noticespage.h`、`src/team4_statistics/noticespage.cpp`
- `include/team4_statistics/auditpage.h`、`src/team4_statistics/auditpage.cpp`

未改动：`statisticsservice.*`、`informationservice.*`、`mainwindow.*`、`CMakeLists.txt`。

> `team4style.h` 是头文件，不加入 CMake 也能正常编译；若希望 IDE 里可见，可在
> `PROJECT_SOURCES` 里补一行 `include/team4_statistics/team4style.h`。

## 四、验证建议

1. 编译后分别用 `admin/admin`、`reader/123456` 打开四个页面，确认样式一致、页签权限不变；
2. 清空公告后确认空状态文案；清空操作日志后确认空状态；
3. 系统设置里把馆名清空、把闭馆时间改到开馆之前，确认错误提示在字段下方；
4. 借一本书后回统计页刷新，确认热门图书/趋势更新，空状态消失。
