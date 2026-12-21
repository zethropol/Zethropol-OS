"""Adaptive desktop behavior engine for Zethropol OS (Stage 9)."""

from __future__ import annotations

from dataclasses import asdict, dataclass
from typing import Any

from .tiers import DesktopFeatureGate, ProductTier

VALID_MODES = ("auto", "balanced", "focus", "gaming", "power-saver", "presentation")
ADVANCED_MODES = ("focus", "gaming", "presentation")


@dataclass(frozen=True)
class DesktopContext:
    user_mode: str = "auto"
    on_battery: bool = False
    battery_percent: int = 100
    fullscreen_active: bool = False
    gaming_session_active: bool = False
    presentation_active: bool = False
    widget_opacity: int = 88
    window_glow_enabled: bool = True
    dnd_on_fullscreen: bool = True
    theme: str = "orbit-chrome-neon-navy"
    tier: str = "community"


@dataclass(frozen=True)
class AdaptiveDesktopDecision:
    active_mode: str
    theme: str
    animation_level: str  # "full" | "reduced" | "minimal"
    window_glow: bool
    widget_opacity: int
    widget_refresh_scale: float
    dnd_active: bool
    tier: str
    tier_downgraded: bool
    reason: str

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)


class AdaptiveDesktopEngine:
    """Deterministically resolves adaptive desktop behavior from system and user context."""

    def evaluate(self, ctx: DesktopContext) -> AdaptiveDesktopDecision:
        tier = ProductTier.parse(ctx.tier)
        gate = DesktopFeatureGate(tier)
        advanced_allowed = gate.is_enabled("desktop.adaptive.advanced_profiles")
        custom_glow_allowed = gate.is_enabled("desktop.visual.custom_window_glow")

        requested = (ctx.user_mode or "auto").strip().lower()
        if requested not in VALID_MODES:
            requested = "auto"

        tier_downgraded = False
        reason = "balanced-default"

        if requested == "auto":
            if ctx.presentation_active and advanced_allowed:
                active_mode = "presentation"
                reason = "auto-presentation-detected"
            elif ctx.gaming_session_active and advanced_allowed:
                active_mode = "gaming"
                reason = "auto-gaming-session"
            elif ctx.on_battery and ctx.battery_percent <= 25:
                active_mode = "power-saver"
                reason = "auto-low-battery"
            elif ctx.fullscreen_active and advanced_allowed:
                active_mode = "focus"
                reason = "auto-fullscreen-focus"
            else:
                active_mode = "balanced"
                reason = "auto-balanced"
        else:
            if requested in ADVANCED_MODES and not advanced_allowed:
                active_mode = "balanced"
                tier_downgraded = True
                reason = f"tier-gated:{requested}->balanced"
            else:
                active_mode = requested
                reason = f"user-selected:{requested}"

        opacity = max(15, min(100, int(ctx.widget_opacity)))
        base_glow = bool(ctx.window_glow_enabled) and (custom_glow_allowed or opacity == 88)

        if active_mode == "power-saver":
            return AdaptiveDesktopDecision(
                active_mode=active_mode,
                theme=ctx.theme,
                animation_level="minimal",
                window_glow=False,
                widget_opacity=min(opacity, 95),
                widget_refresh_scale=2.0,
                dnd_active=False,
                tier=tier.slug(),
                tier_downgraded=tier_downgraded,
                reason=reason,
            )

        if active_mode == "gaming":
            return AdaptiveDesktopDecision(
                active_mode=active_mode,
                theme=ctx.theme,
                animation_level="minimal",
                window_glow=False,
                widget_opacity=opacity,
                widget_refresh_scale=3.0,
                dnd_active=bool(ctx.dnd_on_fullscreen),
                tier=tier.slug(),
                tier_downgraded=tier_downgraded,
                reason=reason,
            )

        if active_mode in ("focus", "presentation"):
            return AdaptiveDesktopDecision(
                active_mode=active_mode,
                theme=ctx.theme,
                animation_level="reduced",
                window_glow=base_glow if active_mode == "focus" else False,
                widget_opacity=opacity,
                widget_refresh_scale=1.5,
                dnd_active=True,
                tier=tier.slug(),
                tier_downgraded=tier_downgraded,
                reason=reason,
            )

        # balanced
        dnd = bool(ctx.fullscreen_active and ctx.dnd_on_fullscreen)
        return AdaptiveDesktopDecision(
            active_mode="balanced",
            theme=ctx.theme,
            animation_level="full",
            window_glow=base_glow,
            widget_opacity=opacity,
            widget_refresh_scale=1.0,
            dnd_active=dnd,
            tier=tier.slug(),
            tier_downgraded=tier_downgraded,
            reason=reason,
        )
