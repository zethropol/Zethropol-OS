"""Zethropol Desktop Experience (Stage 9) — Adaptive desktop, notifications, and tier gating."""

from .adaptive import AdaptiveDesktopDecision, AdaptiveDesktopEngine, DesktopContext
from .coordinator import DesktopExperienceCoordinator
from .notifications import DesktopNotification, NotificationHub, NotificationRouteResult
from .tiers import DesktopFeatureGate, FeatureSpec, ProductTier

__all__ = [
    "AdaptiveDesktopDecision",
    "AdaptiveDesktopEngine",
    "DesktopContext",
    "DesktopExperienceCoordinator",
    "DesktopFeatureGate",
    "DesktopNotification",
    "FeatureSpec",
    "NotificationHub",
    "NotificationRouteResult",
    "ProductTier",
]
