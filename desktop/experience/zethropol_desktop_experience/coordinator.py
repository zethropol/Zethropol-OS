"""Unified coordinator for Zethropol Desktop Experience (Stage 9)."""

from __future__ import annotations

from typing import Any

from .adaptive import AdaptiveDesktopDecision, AdaptiveDesktopEngine, DesktopContext
from .notifications import DesktopNotification, NotificationHub, NotificationRouteResult
from .tiers import DesktopFeatureGate, ProductTier


class DesktopExperienceCoordinator:
    """Combines configuration values, tier gating, adaptive rules, and notification routing."""

    def __init__(self, config_values: dict[str, Any] | None = None) -> None:
        self.config = dict(config_values or {})
        self.engine = AdaptiveDesktopEngine()
        self.notifications = NotificationHub()

    def active_tier(self) -> ProductTier:
        return ProductTier.parse(str(self.config.get("system.product.tier", "community")))

    def feature_gate(self) -> DesktopFeatureGate:
        return DesktopFeatureGate(self.active_tier())

    def evaluate_desktop(
        self,
        *,
        on_battery: bool = False,
        battery_percent: int = 100,
        fullscreen_active: bool = False,
        gaming_session_active: bool = False,
        presentation_active: bool = False,
    ) -> AdaptiveDesktopDecision:
        ctx = DesktopContext(
            user_mode=str(self.config.get("user.desktop.adaptive_mode", "auto")),
            on_battery=on_battery,
            battery_percent=battery_percent,
            fullscreen_active=fullscreen_active,
            gaming_session_active=gaming_session_active,
            presentation_active=presentation_active,
            widget_opacity=int(self.config.get("user.desktop.widget_opacity", 88)),
            window_glow_enabled=bool(self.config.get("user.desktop.window_glow_enabled", True)),
            dnd_on_fullscreen=bool(self.config.get("user.desktop.dnd_on_fullscreen", True)),
            theme=str(self.config.get("user.ui.theme", "orbit-chrome-neon-navy")),
            tier=self.active_tier().slug(),
        )
        return self.engine.evaluate(ctx)

    def route_notification(
        self,
        notification: DesktopNotification,
        decision: AdaptiveDesktopDecision | None = None,
    ) -> NotificationRouteResult:
        active_decision = decision or self.evaluate_desktop()
        return self.notifications.route(
            notification,
            active_decision,
            notifications_enabled=bool(self.config.get("user.notifications.enabled", True)),
            bridge_enabled=bool(self.config.get("user.desktop.notification_bridge_enabled", True)),
        )

    def status_snapshot(self) -> dict[str, Any]:
        decision = self.evaluate_desktop()
        return {
            "theme": decision.theme,
            "tier": decision.tier,
            "decision": decision.to_dict(),
            "features": self.feature_gate().list_features(),
            "queued_notifications": len(self.notifications.digest_queue),
        }
