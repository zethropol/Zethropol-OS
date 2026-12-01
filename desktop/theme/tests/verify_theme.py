#!/usr/bin/env python3
"""Verify Zethropol Neon Navy theme palette, WM colors, Plasma 6 SVGs, QSS, Kvantum, and apply script."""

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
    assert cp["Colors:Window"]["BackgroundNormal"] == "5,8,24"          # #050818
    assert cp["Colors:View"]["BackgroundNormal"] == "10,16,48"          # #0A1030
    assert cp["Colors:Button"]["BackgroundNormal"] == "19,28,74"        # #131C4A
    assert cp["Colors:Window"]["DecorationFocus"] == "0,229,255"        # #00E5FF
    assert cp["Colors:Window"]["DecorationHover"] == "41,121,255"       # #2979FF
    assert cp["Colors:Selection"]["BackgroundNormal"] == "41,121,255"   # #2979FF
    assert cp["Colors:Selection"]["BackgroundAlternate"] == "124,77,255"  # #7C4DFF
    assert cp["Colors:Window"]["ForegroundNormal"] == "255,255,255"     # #FFFFFF
    assert cp["Colors:Window"]["ForegroundInactive"] == "184,216,255"   # #B8D8FF

    # [WM] KWin titlebar colors
    assert cp["WM"]["activeBackground"] == "5,8,24"                     # #050818
    assert cp["WM"]["inactiveBackground"] == "10,16,48"                 # #0A1030
    assert cp["WM"]["activeForeground"] == "255,255,255"                # #FFFFFF
    assert cp["WM"]["activeBlend"] == "0,229,255"                       # #00E5FF
    assert cp["WM"]["inactiveBlend"] == "31,51,112"                     # #1F3370

    # 2. Verify Plasma desktoptheme metadata.json & 6 SVG assets
    dt_dir = root / "plasma" / "desktoptheme" / "zethropol-neon-navy"
    dt_meta = json.loads((dt_dir / "metadata.json").read_text(encoding="utf-8"))
    assert dt_meta["KPackageStructure"] == "Plasma/Theme"
    assert dt_meta["KPlugin"]["Id"] == "zethropol-neon-navy"
    assert dt_meta["KPlugin"]["Name"] == "Zethropol Neon Lacivert"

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
    for token in ["#131C4A", "#0A1030", "#00E5FF", "#2979FF", "#7C4DFF", '0.50', '0.85']:
        assert token in button_raw, f"widgets/button.svg missing token: {token}"

    tasks_svg = dt_dir / "widgets" / "tasks.svg"
    tasks_ids = collect_svg_ids(tasks_svg)
    for state in ["normal", "hover", "focus", "attention"]:
        assert_nine_slice(tasks_ids, state, "widgets/tasks.svg")
    tasks_raw = tasks_svg.read_text(encoding="utf-8")
    assert "#00E5FF" in tasks_raw and "#2979FF" in tasks_raw

    lineedit_svg = dt_dir / "widgets" / "lineedit.svg"
    lineedit_ids = collect_svg_ids(lineedit_svg)
    for state in ["base", "hover", "focus"]:
        assert_nine_slice(lineedit_ids, state, "widgets/lineedit.svg")
    lineedit_raw = lineedit_svg.read_text(encoding="utf-8")
    assert "#050818" in lineedit_raw and "#00E5FF" in lineedit_raw

    # 3. Verify Plasma Look-and-Feel metadata.json & defaults
    lnf_meta = json.loads(
        (root / "plasma" / "look-and-feel" / "org.zethropol.neonnavy.desktop" / "metadata.json").read_text(encoding="utf-8")
    )
    assert lnf_meta["KPackageStructure"] == "Plasma/LookAndFeel"
    assert lnf_meta["KPlugin"]["Id"] == "org.zethropol.neonnavy.desktop"
    assert lnf_meta["X-Plasma-API-Minimum-Version"] == "6.0"

    defaults_txt = (
        root / "plasma" / "look-and-feel" / "org.zethropol.neonnavy.desktop" / "contents" / "defaults"
    ).read_text(encoding="utf-8")
    assert "ColorScheme=ZethropolNeonNavy" in defaults_txt
    assert "name=zethropol-neon-navy" in defaults_txt

    # 4. Verify Qt6 QSS Neon Navy palette & ZethropolButton standard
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

    # 5. Verify Kvantum config palette
    kv = (root / "kvantum" / "ZethropolNeonNavy" / "ZethropolNeonNavy.kvconfig").read_text(encoding="utf-8")
    for token in [
        "window.color=#050818", "base.color=#0A1030", "button.color=#131C4A",
        "light.color=#1F3370", "highlight.color=#2979FF", "link.color=#00E5FF",
        "link.visited.color=#7C4DFF", "text.color=#FFFFFF", "disabled.text.color=#B8D8FF",
    ]:
        assert token in kv, f"Missing required Kvantum token: {token}"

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
        "org.kde.KWin /KWin reconfigure",
        "plasma-plasmashell.service",
    ]:
        assert expected in out, f"Apply script dry-run missing expected step: {expected}\nOutput:\n{out}"

    print("All Zethropol Neon Navy theme SVGs, WM colors, QSS, Kvantum, and apply script checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
