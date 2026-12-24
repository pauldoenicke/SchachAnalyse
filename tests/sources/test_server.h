// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

#include <functional>

struct TestRequest {
    QString path; // with the query
    QHash<QByteArray, QByteArray> headers; // names in lower case
};

struct TestResponse {
    int status = 200;
    QByteArray body = {};
    QList<QByteArray> headers = {}; // complete lines
    bool hangs = false; // accept the request, but never answer
    bool breaksOff = false; // close the connection in the middle of the body
    bool stalls = false; // keep the connection, but stop in the middle of the body
};

// Local HTTP server with invented answers
class TestServer : public QObject
{
public:
    using Handler = std::function<TestResponse(const TestRequest &)>;

    explicit TestServer(Handler handler) : m_handler(std::move(handler))
    {
        connect(&m_server, &QTcpServer::newConnection, this, &TestServer::accept);
        start();
    }

    void start() { m_server.listen(QHostAddress::LocalHost, m_port); m_port = m_server.serverPort(); }
    // Afterwards the server cannot be reached.
    void stop()
    {
        m_server.close();
        for (QTcpSocket *socket : m_server.findChildren<QTcpSocket *>())
            socket->abort();
    }

    QUrl url() const { return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(m_port)); }
    void setHandler(Handler handler) { m_handler = std::move(handler); }

    QList<TestRequest> requests;
    QStringList paths() const
    {
        QStringList paths;
        for (const TestRequest &request : requests)
            paths.append(request.path);
        return paths;
    }
    int openRequests = 0;
    int mostOpenRequests = 0;

private:
    void accept()
    {
        while (QTcpSocket *socket = m_server.nextPendingConnection()) {
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        }
    }

    void read(QTcpSocket *socket)
    {
        // Requests in the tests have no body and arrive in one piece.
        const QList<QByteArray> lines = socket->readAll().split('\n');
        TestRequest request{QString::fromLatin1(lines.first().split(' ').value(1)), {}};
        for (const QByteArray &line : lines.mid(1)) {
            const qsizetype colon = line.indexOf(':');
            if (colon > 0)
                request.headers.insert(line.first(colon).toLower(), line.mid(colon + 1).trimmed());
        }
        requests.append(request);
        mostOpenRequests = std::max(mostOpenRequests, ++openRequests);
        // Later, so that requests at the same time would be noticed.
        QMetaObject::invokeMethod(
            socket, [this, socket, request] { answer(socket, request); }, Qt::QueuedConnection);
    }

    void answer(QTcpSocket *socket, const TestRequest &request)
    {
        const TestResponse response = m_handler(request);
        --openRequests;
        if (response.hangs)
            return;
        QByteArray data = "HTTP/1.1 " + QByteArray::number(response.status) + " Test\r\nConnection: close\r\n";
        for (const QByteArray &header : response.headers)
            data += header + "\r\n";
        data += "Content-Length: " + QByteArray::number(response.body.size() + (response.breaksOff || response.stalls ? 1000 : 0)) + "\r\n\r\n";
        socket->write(data + response.body);
        if (!response.stalls)
            socket->disconnectFromHost();
    }

    quint16 m_port = 0;
    Handler m_handler;
    QTcpServer m_server;
};
