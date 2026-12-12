#pragma once

#include "clipboard/ClipboardTypes.h"

#include <QObject>

namespace zethropol::devicecenter {

class IClipboardAdapter : public QObject {
    Q_OBJECT
public:
    explicit IClipboardAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~IClipboardAdapter() override = default;

    [[nodiscard]] virtual TransportType transportType() const noexcept = 0;
    [[nodiscard]] virtual bool isSupported() const noexcept = 0;

    virtual ClipboardSendResult sendClipboardText(const QString &targetDeviceId,
                                                  const QString &endpointId,
                                                  const ClipboardPayload &payload) = 0;
    virtual void cancelAll() = 0;

signals:
    void remoteClipboardReceived(const QString &sourceDeviceId,
                                 const zethropol::devicecenter::ClipboardPayload &payload);
};

} // namespace zethropol::devicecenter
