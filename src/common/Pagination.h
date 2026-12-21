#ifndef LIBRARY_COMMON_PAGINATION_H
#define LIBRARY_COMMON_PAGINATION_H

#include <QList>
#include <QtGlobal>

namespace Library {

struct PageRequest {
    static constexpr int DefaultPageSize = 20;
    static constexpr int MaximumPageSize = 100;

    int page = 1;
    int pageSize = DefaultPageSize;

    bool isValid() const
    {
        return page >= 1 && pageSize >= 1 && pageSize <= MaximumPageSize;
    }

    qint64 offset() const { return qint64(page - 1) * pageSize; }
};

template <typename T>
struct PageResult {
    QList<T> items;
    int totalItems = 0;
    PageRequest request;

    int totalPages() const
    {
        return request.pageSize > 0
                   ? int((qint64(totalItems) + request.pageSize - 1) / request.pageSize)
                   : 0;
    }
};

} // namespace Library

#endif // LIBRARY_COMMON_PAGINATION_H
