#include "core/PermissionPolicy.h"

namespace zethropol::devicecenter {

bool PermissionPolicy::isSupported(Capability cap) noexcept
{
    switch (cap) {
    case Capability::Notifications:
    case Capability::FileTransfer:
    case Capability::ClipboardSync:
    case Capability::DeviceInfo:
    case Capability::AppManagement:
    case Capability::RemoteControl:
        return true;
    case Capability::RemoteInput:
    case Capability::ScreenMirroring:
        return false;
    }
    return false;
}

DevicePermissionSet PermissionPolicy::defaultPermissions() noexcept
{
    return DevicePermissionSet{};
}

bool PermissionPolicy::isGranted(const DevicePermissionSet &perms, Capability cap) noexcept
{
    if (!isSupported(cap)) {
        return false;
    }
    switch (cap) {
    case Capability::Notifications:
        return perms.notifications;
    case Capability::FileTransfer:
        return perms.fileTransfer;
    case Capability::ClipboardSync:
        return perms.clipboardSync;
    case Capability::DeviceInfo:
        return perms.deviceInfo;
    case Capability::AppManagement:
        return perms.appManagement;
    case Capability::RemoteControl:
        return perms.remoteControl;
    case Capability::RemoteInput:
    case Capability::ScreenMirroring:
        return false;
    }
    return false;
}

DeviceError PermissionPolicy::grant(DevicePermissionSet &perms, Capability cap)
{
    if (!isSupported(cap)) {
        return DeviceError::make(
            DeviceErrorCode::UnsupportedCapability,
            QStringLiteral("Bu yetenek mevcut sürümde desteklenmiyor ve izin verilemez."));
    }
    switch (cap) {
    case Capability::Notifications:
        perms.notifications = true;
        break;
    case Capability::FileTransfer:
        perms.fileTransfer = true;
        break;
    case Capability::ClipboardSync:
        perms.clipboardSync = true;
        break;
    case Capability::DeviceInfo:
        perms.deviceInfo = true;
        break;
    case Capability::AppManagement:
        perms.appManagement = true;
        break;
    case Capability::RemoteControl:
        perms.remoteControl = true;
        break;
    case Capability::RemoteInput:
    case Capability::ScreenMirroring:
        break;
    }
    return DeviceError::ok();
}

void PermissionPolicy::revoke(DevicePermissionSet &perms, Capability cap) noexcept
{
    switch (cap) {
    case Capability::Notifications:
        perms.notifications = false;
        break;
    case Capability::FileTransfer:
        perms.fileTransfer = false;
        break;
    case Capability::ClipboardSync:
        perms.clipboardSync = false;
        break;
    case Capability::DeviceInfo:
        perms.deviceInfo = false;
        break;
    case Capability::AppManagement:
        perms.appManagement = false;
        break;
    case Capability::RemoteControl:
        perms.remoteControl = false;
        break;
    case Capability::RemoteInput:
        perms.remoteInput = false;
        break;
    case Capability::ScreenMirroring:
        perms.screenMirroring = false;
        break;
    }
}

void PermissionPolicy::revokeAll(DevicePermissionSet &perms) noexcept
{
    perms = defaultPermissions();
}

} // namespace zethropol::devicecenter
