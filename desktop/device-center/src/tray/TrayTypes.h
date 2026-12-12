#pragma once

#include <QList>
#include <QString>

namespace zethropol::devicecenter {

enum class TrayVisualStatus {
    Normal = 0,
    Unread = 1,
    ActiveTransfer = 2,
    Error = 3,
    Critical = 4,
};

struct TraySettings {
    bool startMinimizedToTray = false;
    bool minimizeToTrayOnClose = false;
    bool showStatusIndicators = true;
    bool showUnreadBadge = true;

    bool operator==(const TraySettings &other) const noexcept = default;
};

struct TrayStateSnapshot {
    QString iconName = QStringLiteral("zethropol-device-center");
    QString title = QStringLiteral("Zethropol Device Center");
    QString tooltipTitle = QStringLiteral("Zethropol Device Center");
    QString tooltipSubtitle;
    QString badgeText; // e.g. "3", "99+", "!"
    TrayVisualStatus visualStatus = TrayVisualStatus::Normal;
    int unreadCount = 0;
    int criticalCount = 0;
    bool hasCritical = false;
    bool hasActiveTransfer = false;
    bool hasConnectionError = false;
    QString activeProfile = QStringLiteral("normal");
    bool mainWindowVisible = true;

    bool operator==(const TrayStateSnapshot &other) const noexcept = default;
};

struct TrayMenuItem {
    QString id;
    QString label;
    bool enabled = true;
    bool separator = false;
    bool checkable = false;
    bool checked = false;
    QString section; // "devices" | "notifications" | "transfer" | "profile" | "shortcuts" | "quit"
    QList<TrayMenuItem> children;

    bool operator==(const TrayMenuItem &other) const
    {
        return id == other.id
            && label == other.label
            && enabled == other.enabled
            && separator == other.separator
            && checkable == other.checkable
            && checked == other.checked
            && section == other.section
            && children == other.children;
    }
};

inline QString formatTrayBadge(int count, bool hasCritical)
{
    if (hasCritical && count <= 0) {
        return QStringLiteral("!");
    }
    if (count <= 0) {
        return {};
    }
    if (count > 99) {
        return QStringLiteral("99+");
    }
    return QString::number(count);
}

} // namespace zethropol::devicecenter
