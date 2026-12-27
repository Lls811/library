#pragma once

#include "application/contracts/PresentationContracts.h"
#include "common/DataRevisions.h"
#include <QJsonArray>
#include <QJsonObject>
#include <type_traits>

namespace Library::Network {
using namespace Application;

// Explicit allow list for both directions. Never serialize credentials or local SQL records.
template<class Visit> void fields(Book &v, Visit f)
{
    f("id", v.id);
    f("title", v.title);
    f("author", v.author);
    f("category", v.category);
    f("total", v.total);
    f("available", v.available);
    f("publisher", v.publisher);
    f("isbn", v.isbn);
    f("publishedAt", v.publishedAt);
    f("pageCount", v.pageCount);
    f("description", v.description);
    f("coverPath", v.coverPath);
    f("location", v.location);
    f("tags", v.tags);
    f("archived", v.archived);
    f("coverData", v.coverData);
    f("version", v.version);
}

template<class Visit> void fields(Kind &v, Visit f)
{
    f("id", v.id);
    f("code", v.code);
    f("name", v.name);
    f("description", v.description);
    f("enabled", v.enabled);
}

template<class Visit> void fields(Reader &v, Visit f)
{
    f("id", v.id);
    f("name", v.name);
    f("type", v.type);
    f("phone", v.phone);
    f("username", v.username);
    f("enabled", v.enabled);
    f("blacklisted", v.blacklisted);
    f("lastLogin", v.lastLogin);
}

template<class Visit> void fields(Worker &v, Visit f)
{
    f("id", v.id);
    f("employeeNo", v.employeeNo);
    f("name", v.name);
    f("phone", v.phone);
    f("role", v.role);
    f("enabled", v.enabled);
    f("lastLoginDate", v.lastLoginDate);
    f("username", v.username);
    f("isSuperAdmin", v.isSuperAdmin);
}

template<class Visit> void fields(Loan &v, Visit f)
{
    f("readerId", v.readerId);
    f("bookId", v.bookId);
    f("borrowDate", v.borrowDate);
    f("dueDate", v.dueDate);
    f("returnDate", v.returnDate);
    f("returned", v.returned);
    f("renewCount", v.renewCount);
}

template<class Visit> void fields(Reservation &v, Visit f)
{
    f("id", v.id);
    f("readerId", v.readerId);
    f("bookId", v.bookId);
    f("createdDate", v.createdDate);
    f("state", v.state);
    f("readyDate", v.readyDate);
}

template<class Visit> void fields(Session &v, Visit f)
{
    f("userId", v.userId);
    f("username", v.username);
    f("displayName", v.displayName);
    f("role", v.role);
    f("client", v.client);
    f("authenticated", v.authenticated);
    f("isSuperAdmin", v.isSuperAdmin);
}

template<class Visit> void fields(PageRequest &v, Visit f)
{
    f("page", v.page);
    f("pageSize", v.pageSize);
}

template<class Visit> void fields(BookQuery &v, Visit f)
{
    f("keyword", v.keyword);
    f("kindName", v.kindName);
    f("onlyAvailable", v.onlyAvailable);
    f("includeArchived", v.includeArchived);
}

template<class Visit> void fields(BorrowQuery &v, Visit f)
{
    f("keyword", v.keyword);
    f("readerId", v.readerId);
    f("status", v.status);
}

template<class Visit> void fields(WorkerQuery &v, Visit f)
{
    f("keyword", v.keyword);
    f("filterByRole", v.filterByRole);
    f("role", v.role);
    f("status", v.status);
}

template<class Visit> void fields(WorkerSummary &v, Visit f)
{
    f("total", v.total);
    f("enabled", v.enabled);
    f("librarians", v.librarians);
    f("administrators", v.administrators);
    f("superAdministrators", v.superAdministrators);
}

template<class Visit> void fields(StockSummary &v, Visit f)
{
    f("titles", v.titles);
    f("totalCopies", v.totalCopies);
    f("availableCopies", v.availableCopies);
    f("archivedTitles", v.archivedTitles);
}

template<class Visit> void fields(LoanView &v, Visit f)
{
    f("loan", v.loan);
    f("readerLabel", v.readerLabel);
    f("bookLabel", v.bookLabel);
    f("overdue", v.overdue);
    f("overdueDays", v.overdueDays);
    f("fineCents", v.fineCents);
}

template<class Visit> void fields(LoanOverview &v, Visit f)
{
    f("activeLoans", v.activeLoans);
    f("dueSoonLoans", v.dueSoonLoans);
    f("overdueLoans", v.overdueLoans);
    f("availableCopies", v.availableCopies);
}

template<class Visit> void fields(Statistics &v, Visit f)
{
    f("totalTitles", v.totalTitles);
    f("totalCopies", v.totalCopies);
    f("availableCopies", v.availableCopies);
    f("borrowedCopies", v.borrowedCopies);
    f("overdueLoans", v.overdueLoans);
    f("registeredReaders", v.registeredReaders);
    f("activeWorkers", v.activeWorkers);
}

template<class Visit> void fields(SystemInformation &v, Visit f)
{
    f("libraryName", v.libraryName);
    f("openingTime", v.openingTime);
    f("closingTime", v.closingTime);
    f("loanDays", v.loanDays);
    f("maxRenewals", v.maxRenewals);
    f("overdueFineCentsPerDay", v.overdueFineCentsPerDay);
}

template<class Visit> void fields(NoticeRecord &v, Visit f)
{
    f("id", v.id);
    f("title", v.title);
    f("content", v.content);
    f("published", v.published);
    f("createdAt", v.createdAt);
}

template<class Visit> void fields(AuditRecord &v, Visit f)
{
    f("time", v.time);
    f("operatorName", v.operatorName);
    f("action", v.action);
    f("detail", v.detail);
}

template<class Visit> void fields(LoanReminder &v, Visit f)
{
    f("bookId", v.bookId);
    f("bookLabel", v.bookLabel);
    f("dueDate", v.dueDate);
    f("overdueDays", v.overdueDays);
}

template<class Visit> void fields(DashboardSnapshot &v, Visit f)
{
    f("totalCopies", v.totalCopies);
    f("availableCopies", v.availableCopies);
    f("todayLoans", v.todayLoans);
    f("registeredReaders", v.registeredReaders);
    f("popularCategories", v.popularCategories);
    f("recommendedBooks", v.recommendedBooks);
}

template<class Visit> void fields(NotificationSnapshot &v, Visit f)
{
    f("publishedNotices", v.publishedNotices);
    f("overdueLoans", v.overdueLoans);
    f("dueSoonLoans", v.dueSoonLoans);
}

template<class Visit> void fields(DataRevisions &v, Visit f)
{
    f("core", v.core);
    f("settings", v.settings);
    f("notices", v.notices);
    f("audit", v.audit);
}

template<class K, class V, class Visit>
void fields(QPair<K,V> &pair, Visit f)
{
    f("key", pair.first);
    f("value", pair.second);
}

template<class T> struct IsList : std::false_type {};
template<class T> struct IsList<QList<T>> : std::true_type {};
template<> struct IsList<QStringList> : std::true_type {};

template<class T> QJsonValue encode(const T &v)
{
    if constexpr (std::is_enum_v<T>) return int(v);
    else if constexpr (std::is_same_v<T, QByteArray>) return QString::fromLatin1(v.toBase64());
    else if constexpr (std::is_same_v<T, QDate> || std::is_same_v<T, QDateTime>)
        return v.toString(Qt::ISODate);
    else if constexpr (IsList<T>::value) {
        QJsonArray array;
        for (const auto &item : v) array.append(encode(item));
        return array;
    } else if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, QString>) return v;
    else {
        QJsonObject obj;
        T copy(v);
        fields(copy, [&](const char *name, const auto &field) { obj.insert(name, encode(field)); });
        return obj;
    }
}

template<class T> bool decode(QJsonValue j, T &v)
{
    if constexpr (std::is_same_v<T, bool>) {
        if (!j.isBool()) return false;
        v = j.toBool();
    } else if constexpr (std::is_enum_v<T> || std::is_integral_v<T>) {
        if (!j.isDouble()) return false;
        if constexpr (std::is_same_v<T, qint64>) v = qint64(j.toDouble());
        else v = T(j.toInt());
        if (double(v) != j.toDouble()) return false;
    } else if constexpr (std::is_same_v<T, QString>) {
        if (!j.isString()) return false;
        v = j.toString();
    } else if constexpr (std::is_same_v<T, QByteArray>) {
        if (!j.isString()) return false;
        v = QByteArray::fromBase64(j.toString().toLatin1());
        if (QString::fromLatin1(v.toBase64()) != j.toString()) return false;
    } else if constexpr (std::is_same_v<T, QDate> || std::is_same_v<T, QDateTime>) {
        if (!j.isString()) return false;
        v = T::fromString(j.toString(), Qt::ISODate);
        if (!v.isValid() && !j.toString().isEmpty()) return false;
    } else if constexpr (IsList<T>::value) {
        if (!j.isArray()) return false;
        v.clear();
        for (const auto &entry : j.toArray()) {
            typename T::value_type item{};
            if (!decode(entry, item)) return false;
            v.append(item);
        }
    } else {
        if (!j.isObject()) return false;
        const auto obj = j.toObject();
        bool valid = true;
        fields(v, [&](const char *name, auto &field) {
            if (!decode(obj.value(name), field)) valid = false;
        });
        return valid;
    }
    return true;
}

struct Reply {
    OperationResult result;
    QJsonValue data;
    Reply(OperationResult op, QJsonValue value = {}) : result(op), data(value) {}
    QJsonObject json() const;
    int status() const;
    static Reply parse(const QByteArray &body, int status);
};

inline OperationResult invalidResponse()
{
    return OperationResult::failure(QStringLiteral("服务器响应格式错误。"), ErrorCode::Unavailable);
}

template<class T> Reply listReply(const QueryResult<T> &q)
{
    if (!q.ok) return OperationResult::failure(q.message, q.code);
    return {OperationResult::success(), QJsonObject{
        {"items", encode(q.items)}, {"total", q.totalItems}, {"request", encode(q.request)}}};
}

template<class T> QueryResult<T> readList(const Reply &r)
{
    if (!r.result.ok) return QueryResult<T>::failure(r.result);
    const auto obj = r.data.toObject();
    QueryResult<T> q;
    if (!decode(obj["items"], q.items) || !decode(obj["total"], q.totalItems)
        || !decode(obj["request"], q.request) || !q.request.isValid()
        || q.totalItems < q.items.size()) return QueryResult<T>::failure(invalidResponse());
    q.ok = true;
    q.code = ErrorCode::None;
    return q;
}

} // namespace Library::Network
