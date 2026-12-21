"""Commercial product tier model and fail-closed desktop feature gating for Zethropol OS."""

from __future__ import annotations

from dataclasses import dataclass
from enum import IntEnum
from typing import Any


class ProductTier(IntEnum):
    COMMUNITY = 1
    PRO = 2
    ENTERPRISE = 3

    @classmethod
    def parse(cls, raw: str | None) -> "ProductTier":
        normalized = (raw or "community").strip().lower()
        mapping = {
            "community": cls.COMMUNITY,
            "pro": cls.PRO,
            "enterprise": cls.ENTERPRISE,
        }
        if normalized not in mapping:
            return cls.COMMUNITY
        return mapping[normalized]

    def slug(self) -> str:
        return self.name.lower()


@dataclass(frozen=True)
class FeatureSpec:
    feature_id: str
    min_tier: ProductTier
    category: str
    description: str


DESKTOP_FEATURES: dict[str, FeatureSpec] = {
    "desktop.theme.orbit_chrome": FeatureSpec(
        feature_id="desktop.theme.orbit_chrome",
        min_tier=ProductTier.COMMUNITY,
        category="visual",
        description="Orbit Chrome – Neon Navy görsel kimliği ve temel Plasma teması.",
    ),
    "desktop.control_center.core": FeatureSpec(
        feature_id="desktop.control_center.core",
        min_tier=ProductTier.COMMUNITY,
        category="system",
        description="Zethropol Control Center çekirdek yönetim sekmeleri.",
    ),
    "desktop.widgets.core": FeatureSpec(
        feature_id="desktop.widgets.core",
        min_tier=ProductTier.COMMUNITY,
        category="widgets",
        description="Temel masaüstü widget ekosistemi (Hava Durumu, TV, Speedtest, Notlar, Tekno Haber vb.).",
    ),
    "desktop.adaptive.basic": FeatureSpec(
        feature_id="desktop.adaptive.basic",
        min_tier=ProductTier.COMMUNITY,
        category="adaptive",
        description="Temel dengeli ve güç tasarrufu adaptif masaüstü davranışları.",
    ),
    "desktop.notifications.unified": FeatureSpec(
        feature_id="desktop.notifications.unified",
        min_tier=ProductTier.COMMUNITY,
        category="notifications",
        description="Widget ve sistem bildirimlerinin ortak yönlendirme merkezi.",
    ),
    "desktop.adaptive.advanced_profiles": FeatureSpec(
        feature_id="desktop.adaptive.advanced_profiles",
        min_tier=ProductTier.PRO,
        category="adaptive",
        description="Otomatik Odak (Focus), Oyun (Gaming) ve Sunum (Presentation) adaptif profilleri.",
    ),
    "desktop.visual.custom_window_glow": FeatureSpec(
        feature_id="desktop.visual.custom_window_glow",
        min_tier=ProductTier.PRO,
        category="visual",
        description="Gelişmiş Orbit Chrome pencere parıltısı ve özel widget opaklık ön ayarları.",
    ),
    "desktop.notifications.phone_bridge_sync": FeatureSpec(
        feature_id="desktop.notifications.phone_bridge_sync",
        min_tier=ProductTier.PRO,
        category="notifications",
        description="Çoklu cihaz Phone Bridge bildirim senkronizasyonu.",
    ),
    "desktop.ai.quick_assist": FeatureSpec(
        feature_id="desktop.ai.quick_assist",
        min_tier=ProductTier.PRO,
        category="ai",
        description="Masaüstü hızlı ZCI / ZEKANS erişim entegrasyonu.",
    ),
    "desktop.policy.managed_lock": FeatureSpec(
        feature_id="desktop.policy.managed_lock",
        min_tier=ProductTier.ENTERPRISE,
        category="enterprise",
        description="Yönetici tarafından kilitlenen kurumsal tema, bildirim ve profil politikaları.",
    ),
    "desktop.telemetry.fleet_overlay": FeatureSpec(
        feature_id="desktop.telemetry.fleet_overlay",
        min_tier=ProductTier.ENTERPRISE,
        category="enterprise",
        description="Kurumsal filo sağlık ve denetim özeti katmanı.",
    ),
}


class DesktopFeatureGate:
    """Evaluates desktop feature availability strictly (fail-closed for unknown features)."""

    def __init__(self, tier: ProductTier | str = ProductTier.COMMUNITY) -> None:
        self.tier = tier if isinstance(tier, ProductTier) else ProductTier.parse(tier)

    def is_enabled(self, feature_id: str) -> bool:
        spec = DESKTOP_FEATURES.get(feature_id)
        if spec is None:
            return False
        return self.tier >= spec.min_tier

    def describe_feature(self, feature_id: str) -> dict[str, Any]:
        spec = DESKTOP_FEATURES.get(feature_id)
        if spec is None:
            return {
                "feature_id": feature_id,
                "known": False,
                "enabled": False,
                "required_tier": None,
                "active_tier": self.tier.slug(),
            }
        return {
            "feature_id": spec.feature_id,
            "known": True,
            "enabled": self.tier >= spec.min_tier,
            "required_tier": spec.min_tier.slug(),
            "active_tier": self.tier.slug(),
            "category": spec.category,
            "description": spec.description,
        }

    def list_features(self) -> list[dict[str, Any]]:
        return [self.describe_feature(fid) for fid in sorted(DESKTOP_FEATURES.keys())]
