#ifndef LIBRARY_DOMAIN_USER_H
#define LIBRARY_DOMAIN_USER_H

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>

// 读者
struct Reader {
    int id = 0;
    QString name; // 读者编号，姓名。
    QString type; // 读者类型，如学生，教师，校外人员等。
    QString phone; // 联系方式。
    QString username;
    QByteArray passwordSalt;
    QByteArray passwordHash;
    bool enabled = true;
    bool blacklisted = false;
    QDateTime lastLogin;
};

namespace Library {

// 工作人员角色：读者、馆员、管理员。超级管理员通过 isSuperAdmin 标记，权限类别仍为管理员。
enum class WorkerRole { Reader, Librarian, Administrator };

// 工作人员
struct Worker {
    int id = 0;
    QString employeeNo; // 工号，如 L2026001
    QString name;
    QString phone;
    WorkerRole role = WorkerRole::Librarian; // 角色，默认是馆员
    bool enabled = true; // 是否有效工作人员
    QDate lastLoginDate; // 最后登录日期
    QString username;
    QByteArray passwordSalt;
    QByteArray passwordHash;
    bool isSuperAdmin = false; // 仅初始超级管理员为 true，用于管理员账号管理
};

} // namespace Library

#endif // LIBRARY_DOMAIN_USER_H
