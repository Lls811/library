#pragma once

#include "network/Json.h"

namespace Library::Server {
struct Request {
    QString route; // HTTP method and path, relative to /api/v1
    QJsonObject params;
    QString token;
    QString requestId;
    QString peer;
};

Network::Reply dispatch(const Request &request);
} // namespace Library::Server
