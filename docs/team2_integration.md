# 借阅模块接入说明

> 本文原先记录早期 `LibraryDatabase` 单体版本的合并步骤，已不适用于当前代码。当前借阅模块的接入位置如下。

## 当前文件

| 职责 | 文件 |
|---|---|
| 借阅应用服务 | `src/application/LoanApplicationService.h/.cpp` |
| 借阅页面 | `src/presentation/pages/borrowpage.h/.cpp` |
| 仓储接口 | `src/application/ports/Repositories.h` |
| MySQL 借阅/预约仓储 | `src/infrastructure/repositories/MySqlLoanRepository.h/.cpp` |
| 领域对象 | `src/domain/Loan.h`、`src/domain/Book.h`、`src/domain/User.h` |
| 组合根 | `src/infrastructure/ApplicationServices.h/.cpp` |
| 主窗口装配 | `src/presentation/mainwindow/mainwindow.cpp` |

## 接线方式

- `ApplicationServices` 创建 `MySqlLoanRepository`、`MySqlReservationRepository`，并将它们与图书、读者仓储及设置服务注入 `LoanApplicationService`。
- 主窗口通过 `services.loanService` 构造 `BorrowPage`，借阅成功后的页面刷新仍由信号槽编排。
- 数据访问通过仓储端口完成，具体的 MySQL 事务和并发校验封装在 `MySqlLoanRepository.cpp` 中。
- 构建时只需保持 `CMakeLists.txt` 中 `library_core` 的应用服务与基础设施源文件列表完整，测试通过 `tests/team2_circulation/` 覆盖。
