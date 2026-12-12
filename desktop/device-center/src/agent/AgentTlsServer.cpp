#include "agent/AgentTlsServer.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSslConfiguration>
#include <QSslKey>

#include <openssl/bio.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace zethropol::devicecenter::agent {

namespace {

bool isSymlinkPath(const QString &path)
{
    struct stat st{};
    const QByteArray p = QFile::encodeName(path);
    return (::lstat(p.constData(), &st) == 0) && S_ISLNK(st.st_mode);
}

bool readFileNoFollow(const QString &path, QByteArray *outBytes)
{
    const QByteArray p = QFile::encodeName(path);
    const int fd = ::open(p.constData(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 131072) {
        ::close(fd);
        return false;
    }
    QByteArray buf(static_cast<int>(st.st_size), '\0');
    ssize_t total = 0;
    while (total < st.st_size) {
        const ssize_t n = ::read(fd, buf.data() + total, static_cast<size_t>(st.st_size - total));
        if (n <= 0) {
            ::close(fd);
            return false;
        }
        total += n;
    }
    ::close(fd);
    *outBytes = buf;
    return true;
}

bool writeFileAtomicNoFollow(const QString &path, const QByteArray &data, mode_t mode)
{
    if (isSymlinkPath(path)) {
        return false;
    }
    const QString tmpPath = path + QStringLiteral(".tmp.%1").arg(::getpid());
    const QByteArray tmpEncoded = QFile::encodeName(tmpPath);
    const QByteArray dstEncoded = QFile::encodeName(path);

    ::unlink(tmpEncoded.constData());
    const int fd = ::open(tmpEncoded.constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, mode);
    if (fd < 0) {
        return false;
    }
    ::fchmod(fd, mode);
    ssize_t written = 0;
    while (written < data.size()) {
        const ssize_t n = ::write(fd, data.constData() + written, static_cast<size_t>(data.size() - written));
        if (n <= 0) {
            ::close(fd);
            ::unlink(tmpEncoded.constData());
            return false;
        }
        written += n;
    }
    const bool synced = (::fsync(fd) == 0);
    ::close(fd);
    if (!synced || ::rename(tmpEncoded.constData(), dstEncoded.constData()) != 0) {
        ::unlink(tmpEncoded.constData());
        return false;
    }
    return true;
}

bool verifyCertMatchesPrivateKey(const QByteArray &certPem, const QByteArray &keyPem)
{
    BIO *cbio = BIO_new_mem_buf(certPem.constData(), certPem.size());
    BIO *kbio = BIO_new_mem_buf(keyPem.constData(), keyPem.size());
    if (!cbio || !kbio) {
        BIO_free(cbio);
        BIO_free(kbio);
        return false;
    }
    X509 *x509 = PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr);
    EVP_PKEY *pkey = PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr);
    BIO_free(cbio);
    BIO_free(kbio);
    if (!x509 || !pkey) {
        X509_free(x509);
        EVP_PKEY_free(pkey);
        return false;
    }
    const bool matches = (X509_check_private_key(x509, pkey) == 1);
    X509_free(x509);
    EVP_PKEY_free(pkey);
    return matches;
}

bool loadValidatedPersistentTls(const QString &certPath, const QString &keyPath, SelfSignedTlsMaterial *out)
{
    QByteArray certPem, keyPem;
    if (!readFileNoFollow(certPath, &certPem) || !readFileNoFollow(keyPath, &keyPem)) {
        return false;
    }
    const QSslCertificate cert(certPem, QSsl::Pem);
    const QSslKey key(keyPem, QSsl::Ec, QSsl::Pem);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (cert.isNull() || key.isNull() || key.length() != 256) {
        AgentCrypto::secureCleanse(keyPem);
        return false;
    }
    if (cert.effectiveDate() > now || cert.expiryDate() <= now) {
        AgentCrypto::secureCleanse(keyPem);
        return false;
    }
    if (!verifyCertMatchesPrivateKey(certPem, keyPem)) {
        AgentCrypto::secureCleanse(keyPem);
        return false;
    }
    const QByteArray der = cert.toDer();
    if (der.isEmpty()) {
        AgentCrypto::secureCleanse(keyPem);
        return false;
    }
    out->certPem = certPem;
    out->keyPem = keyPem;
    out->certDer = der;
    out->certSha256Pin = QCryptographicHash::hash(der, QCryptographicHash::Sha256);
    out->ok = true;
    return true;
}

} // namespace

AgentTlsServer::AgentTlsServer(QObject *parent)
    : QObject(parent)
{
}

AgentTlsServer::~AgentTlsServer()
{
    stop();
    AgentCrypto::secureCleanse(m_tlsMaterial.keyPem);
}

bool AgentTlsServer::startListening(const QHostAddress &address,
                                    quint16 port,
                                    const QString &commonName,
                                    const QString &persistDir)
{
    stop();
    emit diagnosticStageChanged(QStringLiteral("SERVER_STARTING"),
                                QStringLiteral("%1:%2").arg(address.toString()).arg(port));

    AgentCrypto::secureCleanse(m_tlsMaterial.keyPem);
    m_tlsMaterial = SelfSignedTlsMaterial{};

    if (!persistDir.trimmed().isEmpty()) {
        const QString dirPath = persistDir.trimmed();
        QDir dir(dirPath);
        if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
            emit serverError(QStringLiteral("TLS sertifika dizini oluşturulamadı."));
            return false;
        }
        ::chmod(QFile::encodeName(dirPath).constData(), 0700);

        const QString certPath = dir.filePath(QStringLiteral("tls_server_cert.pem"));
        const QString keyPath = dir.filePath(QStringLiteral("tls_server_key.pem"));

        // Fail-closed on symlink attacks — never overwrite or fall back to ephemeral
        if (isSymlinkPath(certPath) || isSymlinkPath(keyPath)) {
            emit serverError(QStringLiteral("TLS sertifika veya anahtar yolu sembolik bağlantı içeriyor (reddedildi)."));
            return false;
        }

        if (!loadValidatedPersistentTls(certPath, keyPath, &m_tlsMaterial)) {
            m_tlsMaterial = AgentCrypto::generateSelfSignedTlsCertP256(commonName, 365);
            if (!m_tlsMaterial.ok) {
                emit serverError(QStringLiteral("TLS 1.3 P-256 sunucu sertifikası üretilemedi."));
                return false;
            }
            if (!writeFileAtomicNoFollow(keyPath, m_tlsMaterial.keyPem, 0600)
                || !writeFileAtomicNoFollow(certPath, m_tlsMaterial.certPem, 0644)) {
                AgentCrypto::secureCleanse(m_tlsMaterial.keyPem);
                m_tlsMaterial = SelfSignedTlsMaterial{};
                emit serverError(QStringLiteral("Kalıcı TLS sertifikası veya özel anahtarı diske yazılamadı."));
                return false;
            }
        }
    } else {
        m_tlsMaterial = AgentCrypto::generateSelfSignedTlsCertP256(commonName, 365);
        if (!m_tlsMaterial.ok) {
            emit serverError(QStringLiteral("TLS 1.3 P-256 sunucu sertifikası üretilemedi."));
            return false;
        }
    }

    QSslCertificate cert(m_tlsMaterial.certPem, QSsl::Pem);
    QSslKey key(m_tlsMaterial.keyPem, QSsl::Ec, QSsl::Pem);
    if (cert.isNull() || key.isNull()) {
        emit serverError(QStringLiteral("TLS sertifikası veya anahtarı QSsl nesnesine yüklenemedi."));
        return false;
    }

    QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
    sslConfig.setProtocol(QSsl::TlsV1_3);
    sslConfig.setLocalCertificate(cert);
    sslConfig.setPrivateKey(key);
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone); // App-layer P-256 identity verifies peer

    m_server = new QWebSocketServer(QStringLiteral("ZethropolAgentServer"),
                                    QWebSocketServer::SecureMode,
                                    this);
    m_server->setSslConfiguration(sslConfig);

    connect(m_server, &QWebSocketServer::newConnection, this, &AgentTlsServer::onNewConnection);
    connect(m_server, &QWebSocketServer::sslErrors, this, [this](const QList<QSslError> &errors) {
        if (!errors.isEmpty()) {
            emit serverError(errors.first().errorString());
        }
    });

    if (!m_server->listen(address, port)) {
        emit serverError(m_server->errorString());
        stop();
        return false;
    }
    emit diagnosticStageChanged(QStringLiteral("SERVER_LISTENING"),
                                QStringLiteral("%1:%2").arg(m_server->serverAddress().toString()).arg(m_server->serverPort()));
    return true;
}

void AgentTlsServer::setHeartbeatIntervalMs(int intervalMs)
{
    m_heartbeatIntervalMs = qMax(50, intervalMs);
}

void AgentTlsServer::cleanupClientHeartbeat(QWebSocket *ws)
{
    if (QTimer *t = m_heartbeatTimers.take(ws)) {
        t->stop();
        t->disconnect(this);
        delete t;
    }
    m_missedPongs.remove(ws);
}

void AgentTlsServer::stop()
{
    if (m_server) {
        m_server->disconnect(this);
        m_server->close();
    }
    const auto clients = m_clients;
    m_clients.clear();
    for (QWebSocket *ws : clients) {
        cleanupClientHeartbeat(ws);
        if (ws) {
            ws->disconnect(this);
            ws->abort();
            delete ws;
        }
    }
    // Defensive sweep for any remaining timers
    const auto remainingTimers = m_heartbeatTimers.values();
    m_heartbeatTimers.clear();
    m_missedPongs.clear();
    for (QTimer *t : remainingTimers) {
        if (t) {
            t->stop();
            delete t;
        }
    }
    if (m_server) {
        delete m_server;
        m_server = nullptr;
    }
}

bool AgentTlsServer::isListening() const
{
    return m_server && m_server->isListening();
}

quint16 AgentTlsServer::serverPort() const
{
    return m_server ? m_server->serverPort() : 0;
}

QHostAddress AgentTlsServer::serverAddress() const
{
    return m_server ? m_server->serverAddress() : QHostAddress();
}

void AgentTlsServer::onNewConnection()
{
    while (m_server && m_server->hasPendingConnections()) {
        QWebSocket *ws = m_server->nextPendingConnection();
        if (!ws) {
            continue;
        }
        m_clients.insert(ws);
        m_missedPongs.insert(ws, 0);
        auto *hbTimer = new QTimer(this);
        hbTimer->setInterval(m_heartbeatIntervalMs);
        m_heartbeatTimers.insert(ws, hbTimer);

        connect(ws, &QWebSocket::pong, this, [this, ws](quint64 elapsedTime, const QByteArray &) {
            if (m_clients.contains(ws)) {
                m_missedPongs[ws] = 0;
                emit clientPongReceived(ws, elapsedTime);
            }
        });
        connect(hbTimer, &QTimer::timeout, this, [this, ws]() {
            if (!m_clients.contains(ws)) {
                cleanupClientHeartbeat(ws);
                return;
            }
            const int missed = m_missedPongs.value(ws, 0) + 1;
            m_missedPongs[ws] = missed;
            if (missed > kMaxMissedPongs) {
                emit heartbeatTimedOut(ws);
                cleanupClientHeartbeat(ws);
                m_clients.remove(ws);
                ws->abort();
                emit clientDisconnected(ws);
                ws->deleteLater();
                return;
            }
            ws->ping(QByteArrayLiteral("zethropol-hb"));
        });
        hbTimer->start();

        connect(ws, &QWebSocket::binaryMessageReceived, this, [this, ws](const QByteArray &payload) {
            emit binaryFrameReceived(ws, payload);
        });
        connect(ws, &QWebSocket::disconnected, this, [this, ws]() {
            cleanupClientHeartbeat(ws);
            m_clients.remove(ws);
            emit clientDisconnected(ws);
            ws->deleteLater();
        });
        emit diagnosticStageChanged(QStringLiteral("WEBSOCKET_CONNECTED"),
                                    QStringLiteral("peer=%1").arg(ws->peerAddress().toString()));
        emit clientConnected(ws);
    }
}

} // namespace zethropol::devicecenter::agent
