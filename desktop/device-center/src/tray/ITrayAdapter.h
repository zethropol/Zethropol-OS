#pragma once

#include "tray/TrayTypes.h"

#include <QList>
#include <QObject>

namespace zethropol::devicecenter {

class ITrayAdapter : public QObject {
    Q_OBJECT
public:
    explicit ITrayAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~ITrayAdapter() override = default;

    virtual bool initialize() = 0;
    virtual void shutdown() = 0;

    [[nodiscard]] virtual bool isAvailable() const = 0;
    [[nodiscard]] virtual bool isRegistered() const = 0;
    [[nodiscard]] virtual QString backendName() const = 0;

    virtual void updateState(const TrayStateSnapshot &state) = 0;
    virtual void updateMenu(const QList<TrayMenuItem> &items) = 0;

signals:
    void activateRequested();
    void menuActionTriggered(const QString &actionId);
    void registrationChanged(bool registered);
    void watcherReconnected();
};

} // namespace zethropol::devicecenter
