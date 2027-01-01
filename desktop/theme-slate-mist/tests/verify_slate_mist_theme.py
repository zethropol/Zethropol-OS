#!/usr/bin/env python3
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])

required_files = [
    "color-schemes/ZethropolSlateMist.colors",
    "plasma/desktoptheme/zethropol-slate-mist/metadata.json",
    "plasma/look-and-feel/org.zethropol.slatemist.desktop/metadata.json",
    "plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/defaults",
    "plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/splash/Splash.qml",
    "assets/Zethropol-splash.png",
    "kvantum/ZethropolSlateMist/ZethropolSlateMist.kvconfig",
    "qt6/zethropol-slate-mist.qss",
    "assets/wallpapers/zethropol-slate-harbor.jpg",
    "assets/wallpapers/zethropol-slate-mist.jpg",
    "assets/wallpapers/zethropol-slate-fjord.jpg",
    "wallpapers/ZethropolSlateHarbor/metadata.json",
    "wallpapers/ZethropolSlateMist/metadata.json",
    "wallpapers/ZethropolSlateFjord/metadata.json",
    "scripts/zethropol-apply-slate-mist-theme",
]

for rel in required_files:
    p = root / rel
    assert p.exists() and p.stat().st_size > 0, f"Missing or empty: {rel}"

colors = (root / "color-schemes/ZethropolSlateMist.colors").read_text(encoding="utf-8")
assert "ColorScheme=ZethropolSlateMist" in colors
assert "91,168,184" in colors  # Soft Teal accent #5BA8B8

defaults = (root / "plasma/look-and-feel/org.zethropol.slatemist.desktop/contents/defaults").read_text(encoding="utf-8")
assert "Image=ZethropolSlateHarbor" in defaults

for meta_rel in [
    "plasma/desktoptheme/zethropol-slate-mist/metadata.json",
    "plasma/look-and-feel/org.zethropol.slatemist.desktop/metadata.json",
    "wallpapers/ZethropolSlateHarbor/metadata.json",
    "wallpapers/ZethropolSlateMist/metadata.json",
    "wallpapers/ZethropolSlateFjord/metadata.json",
]:
    data = json.loads((root / meta_rel).read_text(encoding="utf-8"))
    assert "KPlugin" in data and data["KPlugin"].get("Id"), f"Invalid metadata: {meta_rel}"

print("PASS: Zethropol Slate Mist theme palette, metadata, default Harbor wallpaper, and 3 wallpapers verified.")
