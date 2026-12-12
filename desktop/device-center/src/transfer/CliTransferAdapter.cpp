#include "transfer/CliTransferAdapter.h"

namespace zethropol::devicecenter {

CliTransferAdapter::CliTransferAdapter(TransportType transport,
                                       IProcessRunner *runner,
                                       QObject *parent)
    : ITransferAdapter(parent)
    , m_transport(transport)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

void CliTransferAdapter::cancel()
{
    if (m_runner) {
        m_runner->cancel();
    }
}

void CliTransferAdapter::startSend(const TransferItem &item,
                                   int timeoutMs,
                                   CompletionCallback callback)
{
    QString toolName;
    QStringList args;
    switch (m_transport) {
    case TransportType::KdeConnect:
        toolName = QStringLiteral("kdeconnect-cli");
        args = {QStringLiteral("--device"), item.transportDeviceId, QStringLiteral("--share"), item.localFilePath};
        break;
    case TransportType::Tailscale:
        toolName = QStringLiteral("tailscale");
        args = {QStringLiteral("file"), QStringLiteral("cp"), item.localFilePath,
                item.transportDeviceId + QLatin1Char(':')};
        break;
    case TransportType::Adb:
        toolName = QStringLiteral("adb");
        args = {QStringLiteral("-s"), item.transportDeviceId, QStringLiteral("push"),
                item.localFilePath,
                item.remoteTargetPath.isEmpty() ? QStringLiteral("/sdcard/Download/") : item.remoteTargetPath};
        break;
    case TransportType::IosUsb:
        if (callback) {
            callback({false, false, 0, QStringLiteral("iOS USB dosya aktarımı bu adaptörde henüz desteklenmiyor.")});
        }
        return;
    }

    const QString bin = m_runner->findExecutable(toolName);
    if (bin.isEmpty()) {
        if (callback) {
            callback({false, false, 0,
                      QStringLiteral("Aktarım aracı sistemde bulunamadı: %1").arg(toolName)});
        }
        return;
    }

    const qint64 totalBytes = item.totalBytes;
    m_runner->runAsync(bin, args, timeoutMs, [callback, totalBytes](const ProcessRunResult &pr) {
        if (!callback) {
            return;
        }
        TransferExecutionResult res;
        if (pr.cancelled) {
            res.cancelled = true;
            res.errorMessage = QStringLiteral("Aktarım kullanıcı tarafından iptal edildi.");
        } else if (pr.timedOut || !pr.started) {
            res.success = false;
            res.errorMessage = pr.errorString.isEmpty()
                ? QStringLiteral("Aktarım zaman aşımına uğradı.")
                : pr.errorString;
        } else if (pr.exitCode != 0) {
            res.success = false;
            res.errorMessage = pr.stdErr.trimmed().isEmpty()
                ? QStringLiteral("Aktarım başarısız (kod: %1)").arg(pr.exitCode)
                : pr.stdErr.trimmed();
        } else {
            res.success = true;
            res.bytesTransferred = totalBytes;
        }
        callback(res);
    });
}

} // namespace zethropol::devicecenter
