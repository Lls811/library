#ifndef LIBRARY_COMMON_SESSION_H
#define LIBRARY_COMMON_SESSION_H

#include "domain/User.h"

#include <QString>

namespace Library {

enum class ClientType { User, Manager }; // 当前使用的客户端类型。

// 保存当前用户信息
struct Session {
    bool authenticated = false;
    int userId = 0; // 当前用户编号。
    QString username; // 登录用户名。
    QString displayName; // 用户显示名称。
    ClientType client = ClientType::User; // 当前使用的客户端类型，默认是用户端。
    WorkerRole role = WorkerRole::Reader; // 当前用户角色，默认是普通读者。
    bool isSuperAdmin = false; // 初始超级管理员标记；权限类别仍为管理员
};

} // namespace Library

#endif // LIBRARY_COMMON_SESSION_H
