#ifndef LIBRARY_COMMON_QUERYRESULT_H
#define LIBRARY_COMMON_QUERYRESULT_H

#include "OperationResult.h"
#include "Pagination.h"

#include <QList>
#include <QString>

namespace Library {

// 读操作结果：分页/列表数据与错误状态一起返回，避免把仓储失败伪装成空数据。
template <typename T>
struct QueryResult {
    bool ok = false;
    ErrorCode code = ErrorCode::Unspecified;
    QString message;
    QList<T> items;
    int totalItems = 0;
    PageRequest request;

    static QueryResult success(const QList<T> &values, const PageRequest &page,
                               int total)
    {
        QueryResult result;
        result.ok = true;
        result.code = ErrorCode::None;
        result.items = values;
        result.request = page;
        result.totalItems = total;
        return result;
    }

    static QueryResult failure(const QString &errorMessage,
                               ErrorCode errorCode = ErrorCode::Unspecified)
    {
        QueryResult result;
        result.ok = false;
        result.code = errorCode;
        result.message = errorMessage;
        return result;
    }

    static QueryResult failure(const OperationResult &operation)
    {
        return failure(operation.message, operation.code);
    }

    bool isEmpty() const { return items.isEmpty(); }
    int size() const { return items.size(); }

    int totalPages() const
    {
        return request.pageSize > 0 && totalItems > 0
                   ? int((qint64(totalItems) + request.pageSize - 1) / request.pageSize)
                   : 0;
    }

    PageResult<T> page() const
    {
        PageResult<T> value;
        value.items = items;
        value.totalItems = totalItems;
        value.request = request;
        return value;
    }
};

template <typename T, typename PageLoader>
QueryResult<T> loadAllPages(PageLoader loader)
{
    QueryResult<T> all;
    PageRequest request;
    request.pageSize = PageRequest::MaximumPageSize;
    for (int pageNumber = 1;; ++pageNumber) {
        request.page = pageNumber;
        PageResult<T> page;
        const auto loaded = loader(request, page);
        if (!loaded.ok) return QueryResult<T>::failure(loaded);
        if (pageNumber == 1) {
            all.request = request;
            all.totalItems = page.totalItems;
        }
        all.items.append(page.items);
        const qint64 loadedThrough = request.offset() + page.items.size();
        if (page.items.size() < request.pageSize || loadedThrough >= page.totalItems) break;
    }
    all.ok = true;
    all.code = ErrorCode::None;
    all.request = request;
    return all;
}

} // namespace Library

#endif // LIBRARY_COMMON_QUERYRESULT_H
