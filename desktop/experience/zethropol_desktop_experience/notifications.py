"""Unified widget and system notification routing for Zethropol Desktop Experience."""

from __future__ import annotations

from dataclasses import asdict, dataclass
from typing import Any

from .adaptive import AdaptiveDesktopDecision
from .tiers import DesktopFeatureGate, ProductTier

VALID_SOURCES = ("system", "widget")
VALID_PRIORITIES = ("low", "normal", "critical")
CRITICAL_SYSTEM_CATEGORIES = ("security", "recovery", "battery", "hardware-fault")


@dataclass(frozen=True)
class DesktopNotification:
    source_type: str  # "system" | "widget"
    source_id: str  # e.g. "zethropol-weather", "zethropol-security"
    category: str  # e.g. "weather", "security", "update", "recovery"
    title: str
    body: str
    priority: str = "normal"  # "low" | "normal" | "critical"


@dataclass(frozen=True)
class NotificationRouteResult:
    delivered_desktop: bool
    queued_for_digest: bool
    forwarded_phone_bridge: bool
    suppressed: bool
    reason: str
    urgency: str
    payload: dict[str, Any]

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)


class NotificationHub:
    """Routes system and widget notifications according to adaptive mode, DND, and tier."""

    def __init__(self) -> None:
        self._digest_queue: list[dict[str, Any]] = []

    @property
    def digest_queue(self) -> list[dict[str, Any]]:
        return list(self._digest_queue)

    def clear_digest(self) -> int:
        count = len(self._digest_queue)
        self._digest_queue.clear()
        return count

    def route(
        self,
        notification: DesktopNotification,
        decision: AdaptiveDesktopDecision,
        *,
        notifications_enabled: bool = True,
        bridge_enabled: bool = True,
    ) -> NotificationRouteResult:
        source_type = notification.source_type if notification.source_type in VALID_SOURCES else "widget"
        priority = notification.priority if notification.priority in VALID_PRIORITIES else "normal"
        category = (notification.category or "general").strip().lower()

        is_critical = priority == "critical" or (
            source_type == "system" and category in CRITICAL_SYSTEM_CATEGORIES
        )
        urgency = "critical" if is_critical else ("low" if priority == "low" else "normal")

        payload = {
            "app_name": f"Zethropol ({notification.source_id})",
            "source_type": source_type,
            "source_id": notification.source_id,
            "category": category,
            "title": notification.title,
            "body": notification.body,
            "urgency": urgency,
            "theme": decision.theme,
        }

        if not notifications_enabled and not is_critical:
            return NotificationRouteResult(
                delivered_desktop=False,
                queued_for_digest=False,
                forwarded_phone_bridge=False,
                suppressed=True,
                reason="notifications-disabled",
                urgency=urgency,
                payload=payload,
            )

        gate = DesktopFeatureGate(ProductTier.parse(decision.tier))
        can_phone_bridge = bool(bridge_enabled and gate.is_enabled("desktop.notifications.phone_bridge_sync"))

        if decision.dnd_active and not is_critical:
            self._digest_queue.append(payload)
            return NotificationRouteResult(
                delivered_desktop=False,
                queued_for_digest=True,
                forwarded_phone_bridge=False,
                suppressed=True,
                reason=f"dnd-queued:{decision.active_mode}",
                urgency=urgency,
                payload=payload,
            )

        return NotificationRouteResult(
            delivered_desktop=True,
            queued_for_digest=False,
            forwarded_phone_bridge=can_phone_bridge and (is_critical or priority == "normal"),
            suppressed=False,
            reason="critical-bypass-dnd" if (decision.dnd_active and is_critical) else "delivered",
            urgency=urgency,
            payload=payload,
        )
