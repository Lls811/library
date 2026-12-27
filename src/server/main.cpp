#include <httplib.h>
#include "server/Api.h"
#include "infrastructure/ApplicationServices.h"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QHostAddress>
#include <QJsonDocument>
#include <QDebug>

using namespace Library;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"host", "HTTP listen IPv4 address. For LAN use the server's private IP.", "address", "127.0.0.1"});
    parser.addOption({"port", "HTTP listen port.", "port", "8080"});
    parser.process(app);
    const QHostAddress address(parser.value("host"));
    bool ok;
    const auto port = parser.value("port").toUShort(&ok);
    if (address.protocol() != QAbstractSocket::IPv4Protocol || !ok || !port) {
        qCritical() << "Expected --host <IPv4> and --port <1-65535>.";
        return 2;
    }
    const auto host = address.toString();
    if (!address.isLoopback())
        qWarning() << "Plain HTTP sends credentials and tokens unencrypted. Use a trusted LAN only.";
    // Never use a desktop user's saved database configuration on the server.
    qputenv("LIBRARY_DB_SOURCE", "env");
    {
        Infrastructure::ApplicationServices startup;
        const auto init = startup.initialize();
        if (!init.ok) {
            qCritical().noquote() << init.message;
            return 1;
        }
    }

    httplib::Server server;
    server.new_task_queue = [] { return new httplib::ThreadPool(6, 64); };
    server.set_payload_max_length(8 * 1024 * 1024);
    server.set_read_timeout(10, 0);
    server.set_write_timeout(15, 0);
    server.set_keep_alive_timeout(2);
    const auto handle = [](const httplib::Request &req, httplib::Response &res) {
        const auto respond = [&](const Network::Reply &reply) {
            res.status = reply.status();
            res.set_header("Cache-Control", "no-store");
            res.set_content(QJsonDocument(reply.json()).toJson(QJsonDocument::Compact).toStdString(),
                            "application/json; charset=utf-8");
        };
        Server::Request request;
        request.route = QString::fromStdString(req.method + " " + req.path.substr(7));
        request.peer = QString::fromStdString(req.remote_addr);
        const auto auth = QString::fromStdString(req.get_header_value("Authorization"));
        if (auth.startsWith("Bearer ")) request.token = auth.mid(7);
        request.requestId = QString::fromStdString(req.get_header_value("Idempotency-Key"));
        if (!req.body.empty()) {
            const auto doc = QJsonDocument::fromJson(QByteArray::fromStdString(req.body));
            if (!doc.isObject() || req.method == "GET" ||
                req.get_header_value("Content-Type").substr(0, 16) != "application/json") {
                respond(OperationResult::failure("需要 JSON 对象。", ErrorCode::Validation));
                return;
            }
            request.params = doc.object();
        }
        for (const auto &param : req.params) {
            const auto name = QString::fromStdString(param.first);
            const auto value = QString::fromStdString(param.second);
            if (req.method != "GET" || request.params.contains(name)) {
                respond(OperationResult::failure("查询参数无效。", ErrorCode::Validation));
                return;
            }
            if (name == "keyword" || name == "kindName" || name == "name") request.params[name] = value;
            else if (value == "true" || value == "false") request.params[name] = value == "true";
            else {
                bool number;
                const auto n = value.toInt(&number);
                if (!number) {
                    respond(OperationResult::failure("查询参数格式错误。", ErrorCode::Validation));
                    return;
                }
                request.params[name] = n;
            }
        }
        respond(Server::dispatch(request));
    };
    const auto paths = R"(/api/v1/.*)";
    server.Get(paths, handle);
    server.Post(paths, handle);
    server.Put(paths, handle);
    server.Delete(paths, handle);
    if (!server.bind_to_port(host.toStdString(), port)) {
        qCritical() << "Cannot bind HTTP server to" << host << "port" << port;
        return 1;
    }
    qInfo().noquote() << QString("LibraryServer listening on http://%1:%2/api/v1").arg(host).arg(port);
    return server.listen_after_bind() ? 0 : 1;
}
