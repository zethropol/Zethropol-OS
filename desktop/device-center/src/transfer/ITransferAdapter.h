#pragma once

#include "transfer/TransferTypes.h"

#include <QObject>
#include <functional>

namespace zethropol::devicecenter {

struct TransferExecutionResult {
    bool success = false;
    bool cancelled = false;
    qint64 bytesTransferred = 0;
    QString errorMessage;
};

class ITransferAdapter : public QObject {
    Q_OBJECT

public:
    using CompletionCallback = std::function<void(const TransferExecutionResult &)>;

    explicit ITransferAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~ITransferAdapter() override = default;

    virtual TransportType transportType() const noexcept = 0;
    virtual bool supportsResume() const noexcept = 0;
    virtual bool isBusy() const noexcept = 0;
    /// When true, the remote receiver (e.g. Android Agent) is the sole authority for
    /// outbound transfer permission; local Linux receiver permission does not pre-block offers.
    virtual bool receiverDecidesFileTransferPermission() const noexcept { return false; }

    virtual void startSend(const TransferItem &item,
                           int timeoutMs,
                           CompletionCallback callback) = 0;
    virtual void cancel() = 0;
};

} // namespace zethropol::devicecenter
