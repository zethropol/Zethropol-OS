#pragma once

#include "IZepicaBackend.h"

#include <QString>
#include <QVector>

#include <memory>

namespace zethropol::zepica {

class ZepicaBackendRegistry {
public:
    void registerBackend(std::shared_ptr<IZepicaBackend> backend);
    std::shared_ptr<IZepicaBackend> findBackend(const QString &backendId) const;
    QVector<std::shared_ptr<IZepicaBackend>> allBackends() const;

private:
    QVector<std::shared_ptr<IZepicaBackend>> m_backends;
};

} // namespace zethropol::zepica
