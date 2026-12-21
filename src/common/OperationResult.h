#ifndef LIBRARY_COMMON_OPERATIONRESULT_H
#define LIBRARY_COMMON_OPERATIONRESULT_H

#include "ErrorCode.h"

#include <QString>

namespace Library {

struct OperationResult {
    bool ok = false;
    QString message;
    ErrorCode code = ErrorCode::Unspecified;

    static OperationResult success(const QString &message = {})
    {
        return {true, message, ErrorCode::None};
    }

    static OperationResult failure(const QString &message,
                                   ErrorCode code = ErrorCode::Unspecified)
    {
        return {false, message, code};
    }
};

} // namespace Library

#endif // LIBRARY_COMMON_OPERATIONRESULT_H
