#ifndef LIBRARY_APPLICATION_DTO_SYSTEMINFORMATION_H
#define LIBRARY_APPLICATION_DTO_SYSTEMINFORMATION_H

#include <QString>

namespace Library {

// 系统信息
struct SystemInformation {
    QString libraryName = QStringLiteral("Books Management System");
    QString openingTime = QStringLiteral("08:00");
    QString closingTime = QStringLiteral("22:00");
    int loanDays = 30; // 默认借阅期限 30 天
    int maxRenewals = 1; // 最多续借次数为 1 次
    int overdueFineCentsPerDay = 0; // 每天逾期罚金
};

} // namespace Library

#endif // LIBRARY_APPLICATION_DTO_SYSTEMINFORMATION_H
