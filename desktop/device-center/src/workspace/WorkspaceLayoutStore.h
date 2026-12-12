#pragma once

#include "workspace/WorkspaceLayoutTypes.h"

#include <QString>

namespace zethropol::devicecenter {

class WorkspaceLayoutStore {
public:
    explicit WorkspaceLayoutStore(const QString &baseDirOverride = QString());

    QString baseDir() const { return m_baseDir; }
    QString workspaceFilePath() const;

    WorkspaceLayoutState load(DeviceError *errorOut = nullptr, bool *fileExistsOut = nullptr) const;
    DeviceError save(const WorkspaceLayoutState &state) const;

private:
    QString m_baseDir;
};

} // namespace zethropol::devicecenter
