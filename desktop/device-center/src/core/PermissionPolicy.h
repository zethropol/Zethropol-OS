#pragma once

#include "core/DeviceTypes.h"

namespace zethropol::devicecenter {

enum class Capability {
    Notifications,
    FileTransfer,
    ClipboardSync,
    DeviceInfo,
    AppManagement,
    RemoteControl,
    RemoteInput,
    ScreenMirroring
};

class PermissionPolicy {
public:
    static bool isSupported(Capability cap) noexcept;
    static DevicePermissionSet defaultPermissions() noexcept;
    static bool isGranted(const DevicePermissionSet &perms, Capability cap) noexcept;
    static DeviceError grant(DevicePermissionSet &perms, Capability cap);
    static void revoke(DevicePermissionSet &perms, Capability cap) noexcept;
    static void revokeAll(DevicePermissionSet &perms) noexcept;
};

} // namespace zethropol::devicecenter
