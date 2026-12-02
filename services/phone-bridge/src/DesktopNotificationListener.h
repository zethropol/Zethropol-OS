#pragma once

#include "PhoneBridgeTypes.h"

#include <QObject>
#include <QProcess>
#include <QString>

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

    static bool isLoopBlockedSource(const QString &appName);
    static EventCategory classifyCategory(const DesktopNotificationEvent &event);
    static EventSeverity classifySeverity(const DesktopNotificationEvent &event, EventCategory category);

signals:
    void notificationCaptured(const zethropol::phonebridge::DesktopNotificationEvent &event);
    void listenerError(const QString &message);

private:
    void processLine(const QString &rawLine);
    void emitCurrentIfReady();
    void resetParserState();

    QProcess *m_process = nullptr;
    QString m_lineBuffer;

    bool m_inNotifyCall = false;
    int m_arrayDepth = 0;
    int m_topStringIndex = 0;
    bool m_expectUrgencyValue = false;
    DesktopNotificationEvent m_current;
};

} // namespace zethropol::phonebridge
