#ifndef LIBRARY_COMMON_ERRORCODE_H
#define LIBRARY_COMMON_ERRORCODE_H

namespace Library {

enum class ErrorCode {
    None,
    Unspecified,
    Validation,
    NotFound,
    Conflict,
    Unauthenticated,
    Forbidden,
    Persistence,
    Unavailable
};

} // namespace Library

#endif // LIBRARY_COMMON_ERRORCODE_H
