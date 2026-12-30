#pragma once

#include "PhoneBridgeTypes.h"

#include <QList>
#include <QString>

namespace zethropol::phonebridge {

struct BridgePersistedState {
    int schemaVersion = 2;
    DeviceProfile device;
    QList<DeviceProfile> devices;
    QString activeDeviceId;
    RelayFilterPolicy filterPolicy;
    QList<RelayNotification> queue;
    QList<RelayNotification> history;
};

class PhoneBridgeStore {
public:
    explicit PhoneBridgeStore(const QString &dataDir = QString());

    QString dataDir() const;
    QString stateFilePath() const;

    bool load(BridgePersistedState *outState, QString *errorOut = nullptr) const;
    bool save(const BridgePersistedState &state, QString *errorOut = nullptr) const;

    static QString defaultDataDir();

private:
    QString m_dataDir;
};

} // namespace zethropol::phonebridge
