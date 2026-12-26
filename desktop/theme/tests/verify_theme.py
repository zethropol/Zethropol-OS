#!/usr/bin/env python3
"""Verify Zethropol Neon Navy theme palette, WM colors, Plasma 6 SVGs, branding assets, 64px panel, and apply script."""

import configparser
import json
import pathlib
import subprocess
import sys
import xml.etree.ElementTree as ET


def collect_svg_ids(svg_path: pathlib.Path) -> set[str]:
    tree = ET.parse(svg_path)
    root = tree.getroot()
    ids: set[str] = set()
    for elem in root.iter():
        el_id = elem.attrib.get("id")
        if el_id:
            ids.add(el_id)
    return ids


def assert_nine_slice(ids: set[str], prefix: str, svg_name: str) -> None:
    p = f"{prefix}-" if prefix else ""
    required = [
        f"{p}center",
        f"{p}top",
        f"{p}bottom",
        f"{p}left",
        f"{p}right",
        f"{p}topleft",
        f"{p}topright",
        f"{p}bottomleft",
        f"{p}bottomright",
    ]
    missing = [item for item in required if item not in ids]
    assert not missing, f"{svg_name} missing 9-slice element IDs: {missing}"


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: verify_theme.py <theme-source-dir>", file=sys.stderr)
        return 2

    root = pathlib.Path(sys.argv[1])

    # 1. Verify KDE color scheme & [WM] RGB values
    colors_path = root / "color-schemes" / "ZethropolNeonNavy.colors"
    assert colors_path.is_file(), f"Missing {colors_path}"
    cp = configparser.ConfigParser(interpolation=None)
    cp.optionxform = str
    cp.read(colors_path, encoding="utf-8")

    assert cp["General"]["ColorScheme"] == "ZethropolNeonNavy"
    assert cp["General"]["Name"] == "Zethropol Neon Navy"
    assert cp["Colors:Window"]["BackgroundNormal"] == "11,19,43"
    assert cp["Colors:View"]["BackgroundNormal"] == "17,29,62"
    assert cp["Colors:Button"]["BackgroundNormal"] == "17,29,62"
    assert cp["Colors:Window"]["DecorationFocus"] == "0,229,255"
    assert cp["Colors:Window"]["DecorationHover"] == "41,121,255"
    assert cp["Colors:Selection"]["BackgroundNormal"] == "41,121,255"
    assert cp["Colors:Selection"]["BackgroundAlternate"] == "128,85,217"
    assert cp["Colors:Window"]["ForegroundNormal"] == "245,248,252"
    assert cp["Colors:Window"]["ForegroundInactive"] == "174,184,197"
    assert cp["Colors:Window"]["ForegroundPositive"] == "32,214,160"
    assert cp["Colors:Window"]["ForegroundNeutral"] == "255,181,71"
    assert cp["Colors:Window"]["ForegroundNegative"] == "255,82,104"

    assert cp["WM"]["activeBackground"] == "11,19,43"
    assert cp["WM"]["inactiveBackground"] == "17,29,62"
    assert cp["WM"]["activeForeground"] == "245,248,252"
    assert cp["WM"]["activeBlend"] == "0,229,255"
    assert cp["WM"]["inactiveBlend"] == "37,54,83"

    # 2. Verify Plasma desktoptheme metadata.json & 6 SVG assets
    dt_dir = root / "plasma" / "desktoptheme" / "zethropol-neon-navy"
    dt_meta = json.loads((dt_dir / "metadata.json").read_text(encoding="utf-8"))
    assert dt_meta["KPackageStructure"] == "Plasma/Theme"
    assert dt_meta["KPlugin"]["Id"] == "zethropol-neon-navy"

    for rel_svg in ["widgets/panel-background.svg", "widgets/background.svg", "dialogs/background.svg"]:
        svg_path = dt_dir / rel_svg
        assert svg_path.is_file(), f"Missing {svg_path}"
        ids = collect_svg_ids(svg_path)
        assert_nine_slice(ids, "", rel_svg)
        assert_nine_slice(ids, "mask", rel_svg)
        raw = svg_path.read_text(encoding="utf-8")
        assert "#050A18" in raw and "#0B132B" in raw

    button_svg = dt_dir / "widgets" / "button.svg"
    button_ids = collect_svg_ids(button_svg)
    for state in ["normal", "hover", "focus", "pressed"]:
        assert_nine_slice(button_ids, state, "widgets/button.svg")
    button_raw = button_svg.read_text(encoding="utf-8")
    for token in ["#111D3E", "#0B132B", "#00E5FF", "#2979FF", "#8055D9", "0.50", "0.85"]:
        assert token in button_raw, f"widgets/button.svg missing token: {token}"

    tasks_svg = dt_dir / "widgets" / "tasks.svg"
    tasks_ids = collect_svg_ids(tasks_svg)
    for state in ["normal", "hover", "focus", "attention"]:
        assert_nine_slice(tasks_ids, state, "widgets/tasks.svg")

    lineedit_svg = dt_dir / "widgets" / "lineedit.svg"
    lineedit_ids = collect_svg_ids(lineedit_svg)
    for state in ["base", "hover", "focus"]:
        assert_nine_slice(lineedit_ids, state, "widgets/lineedit.svg")

    # 3. Verify branding assets (ZCI.png, zethropol-wp.png, Zethropol-splash.png)
    assets_dir = root / "assets"
    for asset_name in ["ZCI.png", "zethropol-wp.png", "Zethropol-splash.png"]:
        asset_path = assets_dir / asset_name
        assert asset_path.is_file() and asset_path.stat().st_size > 0, f"Missing or empty branding asset: {asset_path}"

    login_sound = root / "sounds" / "zethropol" / "stereo" / "desktop-login.oga"
    assert login_sound.is_file() and login_sound.stat().st_size > 0, f"Missing login sound: {login_sound}"
    sound_index = (root / "sounds" / "zethropol" / "index.theme").read_text(encoding="utf-8")
    assert "Name=Zethropol OS" in sound_index and "Inherits=ocean,freedesktop" in sound_index
    notifyrc = (root / "xdg" / "plasma_workspace.notifyrc").read_text(encoding="utf-8")
    assert "desktop-login.oga" in notifyrc and "Action=Sound" in notifyrc

    # 4. Verify Look-and-Feel defaults, Splash, Logout, Layout (64px panel), and Wallpaper package
    lnf_dir = root / "plasma" / "look-and-feel" / "org.zethropol.neonnavy.desktop"
    lnf_meta = json.loads((lnf_dir / "metadata.json").read_text(encoding="utf-8"))
    assert lnf_meta["KPackageStructure"] == "Plasma/LookAndFeel"
    assert lnf_meta["KPlugin"]["Id"] == "org.zethropol.neonnavy.desktop"
    assert lnf_meta["X-Plasma-API-Minimum-Version"] == "6.0"

    defaults_txt = (lnf_dir / "contents" / "defaults").read_text(encoding="utf-8")
    for expected in [
        "ColorScheme=ZethropolNeonNavy",
        "name=zethropol-neon-navy",
        "Image=ZethropolNeonNavy",
        "Theme=org.zethropol.neonnavy.desktop",
        "Height=64",
        "ZCI.png",
        "zethropol-wp.png",
        "Zethropol-splash.png",
    ]:
        assert expected in defaults_txt, f"Look-and-Feel defaults missing: {expected}"

    splash_qml = (lnf_dir / "contents" / "splash" / "Splash.qml").read_text(encoding="utf-8")
    assert "Zethropol-splash.png" in splash_qml and "#050A18" in splash_qml

    logout_qml = (lnf_dir / "contents" / "logout" / "Logout.qml").read_text(encoding="utf-8")
    assert "Zethropol-splash.png" in logout_qml

    layout_js = (lnf_dir / "contents" / "layouts" / "org.kde.plasma.desktop-layout.js").read_text(encoding="utf-8")
    assert "panel.height = 64;" in layout_js
    assert "ZCI.png" in layout_js
    assert "zethropol-wp.png" in layout_js

    for wp_id in ["ZethropolNeonNavy", "ZethropolWaterfallSunset", "ZethropolUtopiaSunset"]:
        wp_meta = json.loads((root / "wallpapers" / wp_id / "metadata.json").read_text(encoding="utf-8"))
        assert wp_meta["KPackageStructure"] == "Wallpaper/Images"
        assert wp_meta["KPlugin"]["Id"] == wp_id

    for wp_file in ["zethropol-twilight-city.png", "zethropol-waterfall-sunset.png", "zethropol-utopia-sunset.png"]:
        wp_path = assets_dir / "wallpapers" / wp_file
        assert wp_path.is_file() and wp_path.stat().st_size > 0, f"Missing wallpaper asset: {wp_path}"

    # 5. Verify Qt6 QSS & Kvantum
    qss = (root / "qt6" / "zethropol-neon-navy.qss").read_text(encoding="utf-8")
    for token in [
        "#050A18", "#0B132B", "#111D3E", "#1B2A4A", "#253653",
        "#00E5FF", "#2979FF", "#8055D9", "#72F1FF", "#1554C0",
        "#F5F8FC", "#DCE3EB", "#AEB8C5", "#657187",
        "rgba(255, 255, 255, 0.50)", "rgba(255, 255, 255, 0.85)",
        "stop:0 #00E5FF, stop:1 #2979FF",
        "stop:0 #2979FF, stop:1 #8055D9",
        "stop:0 #111D3E, stop:1 #0B132B",
    ]:
        assert token in qss, f"Missing required QSS token: {token}"

    kv = (root / "kvantum" / "ZethropolNeonNavy" / "ZethropolNeonNavy.kvconfig").read_text(encoding="utf-8")
    assert "window.color=#0B132B" in kv and "base.color=#111D3E" in kv and "highlight.color=#2979FF" in kv

    # 6. Verify zethropol-apply-theme --dry-run output
    apply_script = root / "scripts" / "zethropol-apply-theme"
    proc = subprocess.run(
        ["bash", str(apply_script), "--dry-run"],
        capture_output=True,
        text=True,
        check=True,
    )
    out = proc.stdout
    for expected in [
        "ZethropolNeonNavy",
        "zethropol-neon-navy",
        "environment.d/zethropol-theme.conf",
        "zethropol-wp.png",
        "ZCI.png",
        "Zethropol-splash.png",
        "height=64",
        "org.zethropol.neonnavy.desktop",
        "desktop-login.oga",
        "org.kde.KWin /KWin reconfigure",
        "plasma-plasmashell.service",
    ]:
        assert expected in out, f"Apply script dry-run missing expected step: {expected}\nOutput:\n{out}"

    print("All Zethropol Neon Navy branding, 64px panel, splash, wallpaper, SVG, WM, QSS, and apply script checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
