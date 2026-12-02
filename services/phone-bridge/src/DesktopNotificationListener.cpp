#include "DesktopNotificationListener.h"

#include <QRegularExpression>
#include <QStandardPaths>

namespace zethropol::phonebridge {

namespace {

QString unescapeDbusString(const QString &raw)
{
    QString out;
    out.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        if (raw[i] == QLatin1Char('\\') && i + 1 < raw.size()) {
            const QChar next = raw[++i];
            if (next == QLatin1Char('n')) out.append(QLatin1Char('\n'));
            else if (next == QLatin1Char('t')) out.append(QLatin1Char('\t'));
            else if (next == QLatin1Char('"')) out.append(QLatin1Char('"'));
            else if (next == QLatin1Char('\\')) out.append(QLatin1Char('\\'));
            else out.append(next);
        } else {
            out.append(raw[i]);
        }
    }
    return out;
}

bool extractQuotedString(const QString &trimmedLine, QString *outValue)
{
    static const QRegularExpression strRe(QStringLiteral("^string\\s+\"(.*)\"$"));
    const QRegularExpressionMatch m = strRe.match(trimmedLine);
    if (!m.hasMatch()) {
        return false;
    }
    if (outValue) {
        *outValue = unescapeDbusString(m.captured(1));
    }
    return true;
}

} // namespace

DesktopNotificationListener::DesktopNotificationListener(QObject *parent)
    : QObject(parent)
{
}

DesktopNotificationListener::~DesktopNotificationListener()
{
    stop();
}

bool DesktopNotificationListener::start(QString *errorOut)
{
    if (isRunning()) {
        return true;
    }

    const QString monitorBin = QStandardPaths::findExecutable(QStringLiteral("dbus-monitor"));
    if (monitorBin.isEmpty()) {
        const QString msg = QStringLiteral("dbus-monitor sistemde bulunamadı; otomatik D-Bus bildirim dinleme devre dışı.");
        if (errorOut) *errorOut = msg;
        emit listenerError(msg);
        return false;
    }

    if (!m_process) {
        m_process = new QProcess(this);
        connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
            const QString chunk = QString::fromUtf8(m_process->readAllStandardOutput());
            feedDbusMonitorOutput(chunk);
        });
        connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
            emit listenerError(QStringLiteral("dbus-monitor süreç hatası: %1").arg(m_process->errorString()));
        });
    }

    resetParserState();
    m_lineBuffer.clear();

    m_process->start(monitorBin, {
        QStringLiteral("--session"),
        QStringLiteral("type='method_call',interface='org.freedesktop.Notifications',member='Notify'")
    });
    if (!m_process->waitForStarted(3000)) {
        const QString msg = QStringLiteral("dbus-monitor başlatılamadı: %1").arg(m_process->errorString());
        if (errorOut) *errorOut = msg;
        emit listenerError(msg);
        return false;
    }
    return true;
}

void DesktopNotificationListener::stop()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->terminate();
        if (!m_process->waitForFinished(1500)) {
            m_process->kill();
            m_process->waitForFinished(1000);
        }
    }
    resetParserState();
}

bool DesktopNotificationListener::isRunning() const
{
    return m_process && m_process->state() == QProcess::Running;
}

void DesktopNotificationListener::resetParserState()
{
    m_inNotifyCall = false;
    m_arrayDepth = 0;
    m_topStringIndex = 0;
    m_expectUrgencyValue = false;
    m_current = DesktopNotificationEvent{};
}

void DesktopNotificationListener::emitCurrentIfReady()
{
    if (!m_inNotifyCall) {
        return;
    }
    if (!m_current.appName.trimmed().isEmpty()
        || !m_current.summary.trimmed().isEmpty()
        || !m_current.body.trimmed().isEmpty()) {
        emit notificationCaptured(m_current);
    }
    resetParserState();
}

void DesktopNotificationListener::flushPendingMessage()
{
    if (!m_lineBuffer.trimmed().isEmpty()) {
        processLine(m_lineBuffer);
        m_lineBuffer.clear();
    }
    emitCurrentIfReady();
}

void DesktopNotificationListener::feedDbusMonitorOutput(const QString &chunk)
{
    m_lineBuffer.append(chunk);
    int nlIdx = m_lineBuffer.indexOf(QLatin1Char('\n'));
    while (nlIdx >= 0) {
        const QString line = m_lineBuffer.left(nlIdx);
        m_lineBuffer.remove(0, nlIdx + 1);
        processLine(line);
        nlIdx = m_lineBuffer.indexOf(QLatin1Char('\n'));
    }
}

void DesktopNotificationListener::processLine(const QString &rawLine)
{
    const QString trimmed = rawLine.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }

    if (trimmed.startsWith(QStringLiteral("method call "))
        || trimmed.startsWith(QStringLiteral("signal "))
        || trimmed.startsWith(QStringLiteral("method return "))
        || trimmed.startsWith(QStringLiteral("error "))) {
        emitCurrentIfReady();
        if (trimmed.startsWith(QStringLiteral("method call "))
            && trimmed.contains(QStringLiteral("interface=org.freedesktop.Notifications"))
            && trimmed.contains(QStringLiteral("member=Notify"))) {
            m_inNotifyCall = true;
            m_arrayDepth = 0;
            m_topStringIndex = 0;
            m_expectUrgencyValue = false;
            m_current = DesktopNotificationEvent{};
        }
        return;
    }

    if (!m_inNotifyCall) {
        return;
    }

    if (trimmed.startsWith(QStringLiteral("array ["))) {
        if (!trimmed.endsWith(QLatin1Char(']'))) {
            ++m_arrayDepth;
        }
        return;
    }
    if (trimmed == QStringLiteral("]")) {
        if (m_arrayDepth > 0) {
            --m_arrayDepth;
        }
        m_expectUrgencyValue = false;
        return;
    }

    if (m_arrayDepth > 0) {
        QString key;
        if (extractQuotedString(trimmed, &key)) {
            if (key.compare(QStringLiteral("urgency"), Qt::CaseInsensitive) == 0) {
                m_expectUrgencyValue = true;
            }
            return;
        }
        if (m_expectUrgencyValue) {
            static const QRegularExpression urgRe(QStringLiteral("variant\\s+byte\\s+(\\d+)"));
            const QRegularExpressionMatch um = urgRe.match(trimmed);
            if (um.hasMatch()) {
                m_current.urgency = qBound(0, um.captured(1).toInt(), 2);
                m_expectUrgencyValue = false;
            }
        }
        return;
    }

    // Top-level Notify arguments:
    // 0: app_name (string), 1: app_icon (string), 2: summary (string), 3: body (string)
    QString strVal;
    if (extractQuotedString(trimmed, &strVal)) {
        if (m_topStringIndex == 0) {
            m_current.appName = strVal;
        } else if (m_topStringIndex == 2) {
            m_current.summary = strVal;
        } else if (m_topStringIndex == 3) {
            m_current.body = strVal;
        }
        ++m_topStringIndex;
        return;
    }

    // Final argument of Notify is int32 expire_timeout
    if (m_topStringIndex >= 3 && trimmed.startsWith(QStringLiteral("int32 "))) {
        emitCurrentIfReady();
    }
}

bool DesktopNotificationListener::isLoopBlockedSource(const QString &appName)
{
    const QString lower = appName.trimmed().toLower();
    if (lower.isEmpty()) {
        return false;
    }
    static const QStringList kBlockedTokens = {
        QStringLiteral("zethropol-phone-bridge"),
        QStringLiteral("zethropol-phone-cli"),
        QStringLiteral("zethropol phone bridge"),
        QStringLiteral("phone-bridge"),
        QStringLiteral("kde connect"),
        QStringLiteral("kdeconnect"),
        QStringLiteral("org.kde.kdeconnect")
    };
    for (const QString &tok : kBlockedTokens) {
        if (lower.contains(tok)) {
            return true;
        }
    }
    return false;
}

EventCategory DesktopNotificationListener::classifyCategory(const DesktopNotificationEvent &event)
{
    const QString haystack = QStringLiteral("%1 %2 %3")
                                 .arg(event.appName, event.summary, event.body)
                                 .toLower();

    static const QStringList kRemoteKeywords = {
        QStringLiteral("rustdesk"), QStringLiteral("tailscale"),
        QStringLiteral("uzak erişim"), QStringLiteral("remote handoff"),
        QStringLiteral("ssh"), QStringLiteral("vnc"), QStringLiteral("rdp")
    };
    for (const QString &kw : kRemoteKeywords) {
        if (haystack.contains(kw)) {
            return EventCategory::RemoteHandoff;
        }
    }

    if (event.urgency >= 2) {
        return EventCategory::ServiceAlert;
    }
    static const QStringList kAlertKeywords = {
        QStringLiteral("systemd"), QStringLiteral("servis"), QStringLiteral("service"),
        QStringLiteral("uyarı"), QStringLiteral("alert"), QStringLiteral("hata"),
        QStringLiteral("error"), QStringLiteral("failed"), QStringLiteral("başarısız"),
        QStringLiteral("kritik"), QStringLiteral("critical"), QStringLiteral("güvenlik"),
        QStringLiteral("security"), QStringLiteral("monitoring")
    };
    for (const QString &kw : kAlertKeywords) {
        if (haystack.contains(kw)) {
            return EventCategory::ServiceAlert;
        }
    }

    static const QStringList kTaskKeywords = {
        QStringLiteral("tamamlandı"), QStringLiteral("bitti"), QStringLiteral("completed"),
        QStringLiteral("finished"), QStringLiteral("derleme"), QStringLiteral("build"),
        QStringLiteral("makepkg"), QStringLiteral("indirme"), QStringLiteral("download"),
        QStringLiteral("hazır")
    };
    for (const QString &kw : kTaskKeywords) {
        if (haystack.contains(kw)) {
            return EventCategory::TaskComplete;
        }
    }

    return EventCategory::SystemEvent;
}

EventSeverity DesktopNotificationListener::classifySeverity(const DesktopNotificationEvent &event,
                                                            EventCategory category)
{
    if (event.urgency >= 2) {
        return EventSeverity::Critical;
    }
    if (event.urgency <= 0) {
        return EventSeverity::Low;
    }
    if (category == EventCategory::ServiceAlert) {
        return EventSeverity::High;
    }
    return EventSeverity::Normal;
}

} // namespace zethropol::phonebridge
