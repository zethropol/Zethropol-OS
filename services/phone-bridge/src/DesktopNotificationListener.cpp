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

bool endsWithUnescapedQuote(const QString &text)
{
    if (!text.endsWith(QLatin1Char('"'))) {
        return false;
    }
    int backslashes = 0;
    for (int i = text.size() - 2; i >= 0 && text[i] == QLatin1Char('\\'); --i) {
        ++backslashes;
    }
    return (backslashes % 2) == 0;
}

bool isContainerOpenLine(const QString &trimmed)
{
    if (trimmed.endsWith(QLatin1Char('['))) {
        return trimmed.startsWith(QStringLiteral("array"))
               || trimmed.contains(QStringLiteral("array ["))
               || trimmed.contains(QStringLiteral("array of bytes ["));
    }
    if (trimmed.endsWith(QLatin1Char('('))) {
        return trimmed.startsWith(QStringLiteral("dict entry("))
               || trimmed.contains(QStringLiteral("dict entry("));
    }
    if (trimmed.endsWith(QLatin1Char('{'))) {
        return trimmed.startsWith(QStringLiteral("struct {"))
               || trimmed.contains(QStringLiteral("struct {"));
    }
    return false;
}

bool isContainerCloseLine(const QString &trimmed)
{
    return trimmed == QStringLiteral("]")
           || trimmed == QStringLiteral(")")
           || trimmed == QStringLiteral("}");
}

} // namespace

DesktopNotificationListener::DesktopNotificationListener(QObject *parent)
    : QObject(parent)
{
    m_restartTimer = new QTimer(this);
    m_restartTimer->setSingleShot(true);
    connect(m_restartTimer, &QTimer::timeout, this, [this]() {
        if (m_stopping || !m_watchdogEnabled || isRunning()) {
            return;
        }
        QString err;
        if (!launchMonitorProcess(&err)) {
            scheduleWatchdogRestart(err.isEmpty()
                ? QStringLiteral("dbus-monitor yeniden başlatılamadı")
                : err);
        }
    });
}

DesktopNotificationListener::~DesktopNotificationListener()
{
    stop();
}

void DesktopNotificationListener::setWatchdogEnabled(bool enabled)
{
    m_watchdogEnabled = enabled;
    if (!enabled && m_restartTimer) {
        m_restartTimer->stop();
    }
}

void DesktopNotificationListener::setMonitorCommandForTesting(const QString &program, const QStringList &arguments)
{
    m_monitorProgramOverride = program;
    m_monitorArgsOverride = arguments;
}

void DesktopNotificationListener::setBackoffIntervalsMsForTesting(const QList<int> &intervalsMs)
{
    if (!intervalsMs.isEmpty()) {
        m_backoffIntervalsMs = intervalsMs;
    }
}

bool DesktopNotificationListener::start(QString *errorOut)
{
    m_stopping = false;
    m_restartAttempt = 0;
    if (m_restartTimer) {
        m_restartTimer->stop();
    }
    if (isRunning()) {
        return true;
    }
    return launchMonitorProcess(errorOut);
}

bool DesktopNotificationListener::launchMonitorProcess(QString *errorOut)
{
    if (m_stopping) {
        return false;
    }
    if (isRunning()) {
        return true;
    }

    const QString monitorBin = m_monitorProgramOverride.isEmpty()
        ? QStandardPaths::findExecutable(QStringLiteral("dbus-monitor"))
        : m_monitorProgramOverride;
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
            if (m_stopping) {
                return;
            }
            emit listenerError(QStringLiteral("dbus-monitor süreç hatası: %1").arg(m_process->errorString()));
        });
        connect(m_process,
                qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this,
                [this](int exitCode, QProcess::ExitStatus exitStatus) {
                    if (m_stopping || !m_watchdogEnabled) {
                        return;
                    }
                    const QString reason = (exitStatus == QProcess::CrashExit)
                        ? QStringLiteral("dbus-monitor beklenmedik şekilde çöktü (çıkış=%1)").arg(exitCode)
                        : QStringLiteral("dbus-monitor beklenmedik şekilde sonlandı (çıkış=%1)").arg(exitCode);
                    scheduleWatchdogRestart(reason);
                });
    }

    resetParserState();
    m_lineBuffer.clear();

    const QStringList args = m_monitorProgramOverride.isEmpty()
        ? QStringList{
              QStringLiteral("--session"),
              QStringLiteral("type='method_call',interface='org.freedesktop.Notifications',member='Notify'")
          }
        : m_monitorArgsOverride;

    m_process->start(monitorBin, args);
    if (!m_process->waitForStarted(3000)) {
        const QString msg = QStringLiteral("dbus-monitor başlatılamadı: %1").arg(m_process->errorString());
        if (errorOut) *errorOut = msg;
        emit listenerError(msg);
        return false;
    }
    return true;
}

void DesktopNotificationListener::scheduleWatchdogRestart(const QString &reason)
{
    if (m_stopping || !m_watchdogEnabled || !m_restartTimer || m_restartTimer->isActive()) {
        return;
    }
    const int idx = qBound(0, m_restartAttempt, m_backoffIntervalsMs.size() - 1);
    const int delayMs = qMax(10, m_backoffIntervalsMs.at(idx));
    ++m_restartAttempt;

    emit listenerError(QStringLiteral("%1; %2 ms sonra yeniden başlatılacak (deneme %3).")
                           .arg(reason)
                           .arg(delayMs)
                           .arg(m_restartAttempt));
    emit watchdogRestartScheduled(m_restartAttempt, delayMs);
    m_restartTimer->start(delayMs);
}

void DesktopNotificationListener::stop()
{
    m_stopping = true;
    if (m_restartTimer) {
        m_restartTimer->stop();
    }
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
    m_inMultilineString = false;
    m_multilineBuffer.clear();
    m_containerDepth = 0;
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

void DesktopNotificationListener::handleParsedString(const QString &value)
{
    if (m_containerDepth > 0) {
        if (value.compare(QStringLiteral("urgency"), Qt::CaseInsensitive) == 0) {
            m_expectUrgencyValue = true;
        }
        return;
    }

    // Top-level Notify arguments:
    // 0: app_name (string), 1: app_icon (string), 2: summary (string), 3: body (string)
    if (m_topStringIndex == 0) {
        m_current.appName = value;
    } else if (m_topStringIndex == 2) {
        m_current.summary = value;
    } else if (m_topStringIndex == 3) {
        m_current.body = value;
    }
    ++m_topStringIndex;
}

void DesktopNotificationListener::processLine(const QString &rawLine)
{
    if (m_inMultilineString) {
        if (rawLine.startsWith(QStringLiteral("method call "))
            || rawLine.startsWith(QStringLiteral("signal "))
            || rawLine.startsWith(QStringLiteral("method return "))
            || rawLine.startsWith(QStringLiteral("error "))) {
            // Malformed/truncated multi-line string interrupted by a new D-Bus frame.
            resetParserState();
        } else {
            m_multilineBuffer.append(QLatin1Char('\n'));
            m_multilineBuffer.append(rawLine);
            if (endsWithUnescapedQuote(rawLine)) {
                m_multilineBuffer.chop(1);
                const QString value = unescapeDbusString(m_multilineBuffer);
                m_inMultilineString = false;
                m_multilineBuffer.clear();
                handleParsedString(value);
            }
            return;
        }
    }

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
            m_inMultilineString = false;
            m_multilineBuffer.clear();
            m_containerDepth = 0;
            m_topStringIndex = 0;
            m_expectUrgencyValue = false;
            m_current = DesktopNotificationEvent{};
        }
        return;
    }

    if (!m_inNotifyCall) {
        return;
    }

    if (isContainerOpenLine(trimmed)) {
        ++m_containerDepth;
        return;
    }
    if (isContainerCloseLine(trimmed)) {
        if (m_containerDepth > 0) {
            --m_containerDepth;
        }
        if (m_containerDepth == 0) {
            m_expectUrgencyValue = false;
        }
        return;
    }

    static const QRegularExpression strStartRe(QStringLiteral("^string\\s+\"(.*)$"));
    const QRegularExpressionMatch sm = strStartRe.match(trimmed);
    if (sm.hasMatch()) {
        const QString rest = sm.captured(1);
        if (endsWithUnescapedQuote(rest)) {
            QString inner = rest;
            inner.chop(1);
            handleParsedString(unescapeDbusString(inner));
        } else {
            m_inMultilineString = true;
            m_multilineBuffer = rest;
        }
        return;
    }

    if (m_containerDepth > 0) {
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
