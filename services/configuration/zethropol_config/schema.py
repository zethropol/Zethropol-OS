"""Typed configuration schema, ownership, and validation rules for Zethropol OS."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any


class ConfigurationError(Exception):
    """Structured configuration error with machine-readable code."""

    def __init__(self, code: str, message: str) -> None:
        super().__init__(message)
        self.code = code
        self.message = message

    def to_dict(self) -> dict[str, str]:
        return {"code": self.code, "message": self.message}


@dataclass(frozen=True)
class ConfigKeySpec:
    key: str
    scope: str  # "system" | "user"
    value_type: str  # "str" | "bool" | "int"
    default: Any
    requires_admin: bool
    allowed_values: tuple[Any, ...] = ()
    min_value: int | None = None
    max_value: int | None = None
    description: str = ""

    def validate(self, value: Any) -> Any:
        if self.value_type == "bool":
            if not isinstance(value, bool):
                raise ConfigurationError("INVALID_TYPE", f"'{self.key}' boolean (true/false) olmalıdır.")
        elif self.value_type == "int":
            if isinstance(value, bool) or not isinstance(value, int):
                raise ConfigurationError("INVALID_TYPE", f"'{self.key}' tam sayı olmalıdır.")
            if self.min_value is not None and value < self.min_value:
                raise ConfigurationError("OUT_OF_RANGE", f"'{self.key}' en az {self.min_value} olmalıdır.")
            if self.max_value is not None and value > self.max_value:
                raise ConfigurationError("OUT_OF_RANGE", f"'{self.key}' en fazla {self.max_value} olmalıdır.")
        elif self.value_type == "str":
            if not isinstance(value, str) or not value.strip():
                raise ConfigurationError("INVALID_TYPE", f"'{self.key}' boş olmayan metin olmalıdır.")
            value = value.strip()
        if self.allowed_values and value not in self.allowed_values:
            raise ConfigurationError(
                "UNSUPPORTED_VALUE",
                f"'{self.key}' için desteklenmeyen değer: {value!r}. İzin verilenler: {list(self.allowed_values)}",
            )
        return value


SCHEMA: dict[str, ConfigKeySpec] = {
    "system.update.channel": ConfigKeySpec(
        key="system.update.channel",
        scope="system",
        value_type="str",
        default="stable",
        requires_admin=True,
        allowed_values=("stable", "testing"),
        description="Sistem güncelleme kanalı.",
    ),
    "system.update.require_pre_snapshot": ConfigKeySpec(
        key="system.update.require_pre_snapshot",
        scope="system",
        value_type="bool",
        default=True,
        requires_admin=True,
        description="Güncelleme öncesi Recovery anlık görüntüsü zorunluluğu.",
    ),
    "system.recovery.auto_snapshot_retention": ConfigKeySpec(
        key="system.recovery.auto_snapshot_retention",
        scope="system",
        value_type="int",
        default=10,
        requires_admin=True,
        min_value=1,
        max_value=50,
        description="Otomatik saklanacak anlık görüntü sayısı.",
    ),
    "system.power.default_profile": ConfigKeySpec(
        key="system.power.default_profile",
        scope="system",
        value_type="str",
        default="balanced",
        requires_admin=True,
        allowed_values=("power-saver", "balanced", "performance"),
        description="Sistem varsayılan güç profili.",
    ),
    "user.ui.theme": ConfigKeySpec(
        key="user.ui.theme",
        scope="user",
        value_type="str",
        default="orbit-chrome-neon-navy",
        requires_admin=False,
        allowed_values=("orbit-chrome-neon-navy",),
        description="Kullanıcı arayüzü görsel teması.",
    ),
    "user.notifications.enabled": ConfigKeySpec(
        key="user.notifications.enabled",
        scope="user",
        value_type="bool",
        default=True,
        requires_admin=False,
        description="Masaüstü bildirimlerinin etkinliği.",
    ),
    "user.desktop.adaptive_mode": ConfigKeySpec(
        key="user.desktop.adaptive_mode",
        scope="user",
        value_type="str",
        default="auto",
        requires_admin=False,
        allowed_values=("auto", "balanced", "focus", "gaming", "power-saver", "presentation"),
        description="Adaptif masaüstü davranış modu.",
    ),
    "user.desktop.widget_opacity": ConfigKeySpec(
        key="user.desktop.widget_opacity",
        scope="user",
        value_type="int",
        default=88,
        requires_admin=False,
        min_value=15,
        max_value=100,
        description="Masaüstü widget varsayılan opaklık yüzdesi.",
    ),
    "user.desktop.window_glow_enabled": ConfigKeySpec(
        key="user.desktop.window_glow_enabled",
        scope="user",
        value_type="bool",
        default=True,
        requires_admin=False,
        description="Orbit Chrome pencere kenar parıltısı etkinliği.",
    ),
    "user.desktop.notification_bridge_enabled": ConfigKeySpec(
        key="user.desktop.notification_bridge_enabled",
        scope="user",
        value_type="bool",
        default=True,
        requires_admin=False,
        description="Widget ve sistem bildirimlerinin ortak köprü üzerinden yönlendirilmesi.",
    ),
    "user.desktop.dnd_on_fullscreen": ConfigKeySpec(
        key="user.desktop.dnd_on_fullscreen",
        scope="user",
        value_type="bool",
        default=True,
        requires_admin=False,
        description="Tam ekran veya oyun oturumunda düşük öncelikli bildirimleri bastırma.",
    ),
    "system.product.tier": ConfigKeySpec(
        key="system.product.tier",
        scope="system",
        value_type="str",
        default="community",
        requires_admin=True,
        allowed_values=("community", "pro", "enterprise"),
        description="Zethropol OS ticari ürün seviyesi (Community, Pro, Enterprise).",
    ),
}


def get_spec(key: str) -> ConfigKeySpec:
    spec = SCHEMA.get(key)
    if spec is None:
        raise ConfigurationError("UNKNOWN_KEY", f"Bilinmeyen yapılandırma anahtarı: '{key}'")
    return spec
