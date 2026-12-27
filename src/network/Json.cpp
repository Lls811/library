#include "network/Json.h"
#include <QJsonDocument>

namespace Library::Network {
namespace {
struct Status { ErrorCode code; int http; const char *name; };
constexpr Status codes[] = {
    {ErrorCode::None, 200, "None"}, {ErrorCode::Validation, 400, "Validation"},
    {ErrorCode::Unauthenticated, 401, "Unauthenticated"}, {ErrorCode::Forbidden, 403, "Forbidden"},
    {ErrorCode::NotFound, 404, "NotFound"}, {ErrorCode::Conflict, 409, "Conflict"},
    {ErrorCode::Persistence, 500, "Persistence"}, {ErrorCode::Unavailable, 503, "Unavailable"},
    {ErrorCode::Unspecified, 500, "Unspecified"}
};

const Status &statusFor(ErrorCode code)
{
    for (const auto &entry : codes) if (entry.code == code) return entry;
    return codes[8];
}
}

int Reply::status() const { return statusFor(result.code).http; }

QJsonObject Reply::json() const
{
    // Low-level SQL diagnostics stay on the server.
    return {{"ok", result.ok}, {"code", statusFor(result.code).name},
            {"message", status() >= 500 ? QStringLiteral("服务器暂时不可用，请稍后重试。") : result.message},
            {"data", result.ok ? data : QJsonValue()}};
}

Reply Reply::parse(const QByteArray &body, int status)
{
    const auto o = QJsonDocument::fromJson(body).object();
    for (const auto &s : codes) {
        if (status == s.http && o["code"].toString() == s.name && o["ok"].isBool()
            && o["ok"].toBool() == (s.code == ErrorCode::None) && o["message"].isString())
            return {OperationResult{o["ok"].toBool(), o["message"].toString(), s.code}, o["data"]};
    }
    return invalidResponse();
}
} // namespace Library::Network
