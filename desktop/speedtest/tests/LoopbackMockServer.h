#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

namespace zethropol::speedtest::test {

/// Loopback-only HTTP/1.1 mock server for deterministic CTest verification.
/// Never exposed or presented as a real internet speed test server.
class LoopbackMockServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit LoopbackMockServer(QObject *parent = nullptr)
        : QTcpServer(parent)
        , m_downloadBody(512 * 1024, 'Z') // 512 KiB per GET /garbage
    {
        connect(this, &QTcpServer::newConnection, this, &LoopbackMockServer::onNewConnection);
    }

    bool start()
    {
        return listen(QHostAddress::LocalHost, 0);
    }

    QString baseUrl() const
    {
        return QStringLiteral("http://127.0.0.1:%1").arg(serverPort());
    }

    void setFailMode(bool fail) { m_failMode = fail; }

private slots:
    void onNewConnection()
    {
        while (hasPendingConnections()) {
            QTcpSocket *sock = nextPendingConnection();
            connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);

            auto *buf = new QByteArray();
            auto *responded = new bool(false);
            connect(sock, &QObject::destroyed, [buf, responded]() {
                delete buf;
                delete responded;
            });

            connect(sock, &QTcpSocket::readyRead, sock, [this, sock, buf, responded]() {
                buf->append(sock->readAll());
                if (*responded) {
                    return;
                }
                const int headerEnd = buf->indexOf("\r\n\r\n");
                if (headerEnd < 0) {
                    return;
                }
                const QByteArray header = buf->left(headerEnd);
                const QByteArray firstLine = header.left(header.indexOf("\r\n"));

                if (m_failMode) {
                    *responded = true;
                    sock->write("HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    sock->disconnectFromHost();
                    return;
                }

                if (firstLine.startsWith("POST ")) {
                    // Parse Content-Length to wait for body before responding
                    qint64 contentLen = 0;
                    const QList<QByteArray> lines = header.split('\n');
                    for (const QByteArray &ln : lines) {
                        if (ln.toLower().startsWith("content-length:")) {
                            contentLen = ln.mid(15).trimmed().toLongLong();
                        }
                    }
                    const qint64 bodyReceived = buf->size() - (headerEnd + 4);
                    if (bodyReceived < contentLen) {
                        return;
                    }
                    *responded = true;
                    sock->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    sock->disconnectFromHost();
                    return;
                }

                *responded = true;
                if (firstLine.contains("/garbage")) {
                    const QByteArray resp =
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Type: application/octet-stream\r\n"
                        "Content-Length: " + QByteArray::number(m_downloadBody.size()) + "\r\n"
                        "Connection: close\r\n\r\n";
                    sock->write(resp);
                    sock->write(m_downloadBody);
                    sock->disconnectFromHost();
                } else {
                    sock->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    sock->disconnectFromHost();
                }
            });
        }
    }

private:
    QByteArray m_downloadBody;
    bool m_failMode = false;
};

} // namespace zethropol::speedtest::test
