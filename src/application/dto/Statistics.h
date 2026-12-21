#ifndef LIBRARY_APPLICATION_DTO_STATISTICS_H
#define LIBRARY_APPLICATION_DTO_STATISTICS_H

namespace Library {

// 统计信息
struct Statistics {
    int totalTitles = 0; // 图书种类总数
    int totalCopies = 0; // 图书册数总数
    int availableCopies = 0; // 当前可借出的图书册数
    int borrowedCopies = 0; // 当前已借出的图书册数
    int overdueLoans = 0; // 逾期借阅记录数量
    int registeredReaders = 0; // 已注册读者数量
    int activeWorkers = 0; // 当前启用的工作人员数量
};

} // namespace Library

#endif // LIBRARY_APPLICATION_DTO_STATISTICS_H
