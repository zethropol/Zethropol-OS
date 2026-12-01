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
    assert cp["General"]["Name"] == "Zethropol Neon Lacivert"
    assert cp["Colors:Window"]["BackgroundNormal"] == "5,8,24"
    assert cp["Colors:View"]["BackgroundNormal"] == "10,16,48"
    assert cp["Colors:Button"]["BackgroundNormal"] == "19,28,74"
    assert cp["Colors:Window"]["DecorationFocus"] == "0,229,255"
    assert cp["Colors:Window"]["DecorationHover"] == "41,121,255"
    assert cp["Colors:Selection"]["BackgroundNormal"] == "41,121,255"
    assert cp["Colors:Selection"]["BackgroundAlternate"] == "124,77,255"
    assert cp["Colors:Window"]["ForegroundNormal"] == "255,255,255"
    assert cp["Colors:Window"]["ForegroundInactive"] == "184,216,255"

    assert cp["WM"]["activeBackground"] == "5,8,24"
    assert cp["WM"]["inactiveBackground"] == "10,16,48"
    assert cp["WM"]["activeForeground"] == "255,255,255"
    assert cp["WM"]["activeBlend"] == "0,229,255"
    assert cp["WM"]["inactiveBlend"] == "31,51,112"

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
        assert "#050818" in raw and "#0A1030" in raw

    button_svg = dt_dir / "widgets" / "button.svg"
    button_ids = collect_svg_ids(button_svg)
    for state in ["normal", "hover", "focus", "pressed"]:
        assert_nine_slice(button_ids, state, "widgets/button.svg")
    button_raw = button_svg.read_text(encoding="utf-8")
    for token in ["#131C4A", "#0A1030", "#00E5FF", "#2979FF", "#7C4DFF", "0.50", "0.85"]:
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
    assert "Zethropol-splash.png" in splash_qml and "#050818" in splash_qml

    logout_qml = (lnf_dir / "contents" / "logout" / "Logout.qml").read_text(encoding="utf-8")
    assert "Zethropol-splash.png" in logout_qml

    layout_js = (lnf_dir / "contents" / "layouts" / "org.kde.plasma.desktop-layout.js").read_text(encoding="utf-8")
    assert "panel.height = 64;" in layout_js
    assert "ZCI.png" in layout_js
    assert "zethropol-wp.png" in layout_js

    wp_meta = json.loads((root / "wallpapers" / "ZethropolNeonNavy" / "metadata.json").read_text(encoding="utf-8"))
    assert wp_meta["KPackageStructure"] == "Wallpaper/Images"
    assert wp_meta["KPlugin"]["Id"] == "ZethropolNeonNavy"

    # 5. Verify Qt6 QSS & Kvantum
    qss = (root / "qt6" / "zethropol-neon-navy.qss").read_text(encoding="utf-8")
    for token in [
        "#050818", "#0A1030", "#131C4A", "#1F3370",
        "#00E5FF", "#2979FF", "#7C4DFF", "#FFFFFF", "#B8D8FF",
        "rgba(255, 255, 255, 0.50)", "rgba(255, 255, 255, 0.85)",
        "stop:0 #00E5FF, stop:1 #2979FF",
        "stop:0 #2979FF, stop:1 #7C4DFF",
        "stop:0 #131C4A, stop:1 #0A1030",
    ]:
        assert token in qss, f"Missing required QSS token: {token}"

    kv = (root / "kvantum" / "ZethropolNeonNavy" / "ZethropolNeonNavy.kvconfig").read_text(encoding="utf-8")
    assert "window.color=#050818" in kv and "highlight.color=#2979FF" in kv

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
        "org.kde.KWin /KWin reconfigure",
        "plasma-plasmashell.service",
    ]:
        assert expected in out, f"Apply script dry-run missing expected step: {expected}\nOutput:\n{out}"

    print("All Zethropol Neon Navy branding, 64px panel, splash, wallpaper, SVG, WM, QSS, and apply script checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
