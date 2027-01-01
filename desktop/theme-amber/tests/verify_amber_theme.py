#!/usr/bin/env python3
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])

required_files = [
    "color-schemes/ZethropolAmberNight.colors",
    "plasma/desktoptheme/zethropol-amber-night/metadata.json",
    "plasma/look-and-feel/org.zethropol.ambernight.desktop/metadata.json",
    "plasma/look-and-feel/org.zethropol.ambernight.desktop/contents/defaults",
    "plasma/look-and-feel/org.zethropol.ambernight.desktop/contents/splash/Splash.qml",
    "assets/Zethropol-splash.png",
    "kvantum/ZethropolAmberNight/ZethropolAmberNight.kvconfig",
    "qt6/zethropol-amber-night.qss",
    "assets/wallpapers/zethropol-amber-night.jpg",
    "assets/wallpapers/zethropol-amber-citadel.jpg",
    "assets/wallpapers/zethropol-amber-harbor.jpg",
    "wallpapers/ZethropolAmberNight/metadata.json",
    "wallpapers/ZethropolAmberCitadel/metadata.json",
    "wallpapers/ZethropolAmberHarbor/metadata.json",
    "scripts/zethropol-apply-amber-theme",
]

for rel in required_files:
    p = root / rel
    assert p.exists() and p.stat().st_size > 0, f"Missing or empty: {rel}"

colors = (root / "color-schemes/ZethropolAmberNight.colors").read_text(encoding="utf-8")
assert "ColorScheme=ZethropolAmberNight" in colors
assert "217,119,6" in colors  # Molten amber accent #D97706

for meta_rel in [
    "plasma/desktoptheme/zethropol-amber-night/metadata.json",
    "plasma/look-and-feel/org.zethropol.ambernight.desktop/metadata.json",
    "wallpapers/ZethropolAmberNight/metadata.json",
    "wallpapers/ZethropolAmberCitadel/metadata.json",
    "wallpapers/ZethropolAmberHarbor/metadata.json",
]:
    data = json.loads((root / meta_rel).read_text(encoding="utf-8"))
    assert "KPlugin" in data and data["KPlugin"].get("Id"), f"Invalid metadata: {meta_rel}"

print("PASS: Zethropol Amber Night theme palette, metadata, and 3 wallpapers verified.")
