#include "ZepicaBackendRegistry.h"

namespace zethropol::zepica {

QString deviceIdentitySourceToString(DeviceIdentitySource s)
{
    switch (s) {
    case DeviceIdentitySource::PciBdf: return QStringLiteral("pci_bdf");
    case DeviceIdentitySource::ApiDeviceUuid: return QStringLiteral("api_device_uuid");
    case DeviceIdentitySource::Unknown: return QStringLiteral("unknown");
    }
    return QStringLiteral("unknown");
}

void ZepicaBackendRegistry::registerBackend(std::shared_ptr<IZepicaBackend> backend)
{
    if (!backend || backend->backendId().trimmed().isEmpty()) {
        return;
    }
    for (int i = 0; i < m_backends.size(); ++i) {
        if (m_backends.at(i)->backendId() == backend->backendId()) {
            m_backends[i] = std::move(backend);
            return;
        }
    }
    m_backends.push_back(std::move(backend));
}

std::shared_ptr<IZepicaBackend> ZepicaBackendRegistry::findBackend(const QString &backendId) const
{
    const QString wanted = backendId.trimmed().toLower();
    for (const auto &b : m_backends) {
        if (b && b->backendId().toLower() == wanted) {
            return b;
        }
    }
    return nullptr;
}

QVector<std::shared_ptr<IZepicaBackend>> ZepicaBackendRegistry::allBackends() const
{
    return m_backends;
}

} // namespace zethropol::zepica
