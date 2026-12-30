#pragma once

#include "PhoneBridgeTypes.h"

#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace zethropol::phonebridge {

struct DesktopNotificationEvent {
    QString appName;
    QString summary;
    QString body;
    int urgency = 1; // 0=low, 1=normal, 2=critical
};

class DesktopNotificationListener : public QObject {
    Q_OBJECT

public:
    explicit DesktopNotificationListener(QObject *parent = nullptr);
    ~DesktopNotificationListener() override;

    bool start(QString *errorOut = nullptr);
    void stop();
    bool isRunning() const;

    // Feed raw dbus-monitor output (also used directly in unit tests)
    void feedDbusMonitorOutput(const QString &chunk);
    void flushPendingMessage();

    // Watchdog / test configuration hooks
    void setWatchdogEnabled(bool enabled);
    bool isWatchdogEnabled() const { return m_watchdogEnabled; }
    int restartAttempts() const { return m_restartAttempt; }
    bool isRestartScheduled() const { return m_restartTimer && m_restartTimer->isActive(); }
    void setMonitorCommandForTesting(const QString &program, const QStringList &arguments);
    void setBackoffIntervalsMsForTesting(const QList<int> &intervalsMs);

    static bool isLoopBlockedSource(const QString &appName);
    static EventCategory classifyCategory(const DesktopNotificationEvent &event);
    static EventSeverity classifySeverity(const DesktopNotificationEvent &event, EventCategory category);

signals:
    void notificationCaptured(const zethropol::phonebridge::DesktopNotificationEvent &event);
    void listenerError(const QString &message);
    void watchdogRestartScheduled(int attempt, int delayMs);

private:
    bool launchMonitorProcess(QString *errorOut = nullptr);
    void scheduleWatchdogRestart(const QString &reason);
    void processLine(const QString &rawLine);
    void handleParsedString(const QString &value);
    void emitCurrentIfReady();
    void resetParserState();

    QProcess *m_process = nullptr;
    QTimer *m_restartTimer = nullptr;
    QString m_lineBuffer;

    QString m_monitorProgramOverride;
    QStringList m_monitorArgsOverride;
    QList<int> m_backoffIntervalsMs = {2000, 5000, 15000};
    bool m_watchdogEnabled = true;
    bool m_stopping = false;
    int m_restartAttempt = 0;

    bool m_inNotifyCall = false;
    bool m_inMultilineString = false;
    QString m_multilineBuffer;
    int m_containerDepth = 0;
    int m_topStringIndex = 0;
    bool m_expectUrgencyValue = false;
    DesktopNotificationEvent m_current;
};

} // namespace zethropol::phonebridge
