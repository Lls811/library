#ifndef LIBRARY_DOMAIN_LOAN_H
#define LIBRARY_DOMAIN_LOAN_H

#include <QDate>

// 借阅记录
struct Loan {
    int readerId = 0; // 借阅记录属于哪位读者。
    int bookId = 0; // 借的是哪本书。
    QDate borrowDate; // 借阅日期
    QDate dueDate; // 应还日期。
    QDate returnDate; // 实际归还日期。
    bool returned = false; // 是否已归还
    int renewCount = 0; // 已续借次数（上限来自系统设置）
};

// 预约状态：排队中 -> 待取书 -> 已借出；排队中/待取书都可以取消。
enum class ReservationState {
    Waiting = 0,   // 排队中，等待有人归还
    Ready = 1,     // 已到书，等待读者来取
    Fulfilled = 2, // 读者已来借走
    Cancelled = 3  // 读者主动取消
};

// 图书预约：读者对无可借库存的图书排队，归还时按预约先后自动晋升。
struct Reservation {
    int id = 0; // 预约编号
    int readerId = 0; // 预约人
    int bookId = 0; // 预约的图书
    QDate createdDate; // 预约日期
    ReservationState state = ReservationState::Waiting; // 当前状态
    QDate readyDate; // 到书待取的日期，仅 Ready 状态有值
};

#endif // LIBRARY_DOMAIN_LOAN_H
