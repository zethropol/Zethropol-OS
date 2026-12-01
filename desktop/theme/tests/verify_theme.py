#!/usr/bin/env python3
"""Verify Zethropol Neon Navy theme palette, metadata, QSS button standard, and Kvantum config."""

import configparser
import json
import pathlib
import sys


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: verify_theme.py <theme-source-dir>", file=sys.stderr)
        return 2

    root = pathlib.Path(sys.argv[1])

    # 1. Verify KDE color scheme RGB values
    colors_path = root / "color-schemes" / "ZethropolNeonNavy.colors"
    assert colors_path.is_file(), f"Missing {colors_path}"
    cp = configparser.ConfigParser(interpolation=None)
    cp.optionxform = str
    cp.read(colors_path, encoding="utf-8")

    assert cp["General"]["ColorScheme"] == "ZethropolNeonNavy"
    assert cp["General"]["Name"] == "Zethropol Neon Lacivert"
    assert cp["Colors:Window"]["BackgroundNormal"] == "5,8,24"        # #050818
    assert cp["Colors:View"]["BackgroundNormal"] == "10,16,48"        # #0A1030
    assert cp["Colors:Button"]["BackgroundNormal"] == "19,28,74"      # #131C4A
    assert cp["Colors:Window"]["DecorationFocus"] == "0,229,255"      # #00E5FF
    assert cp["Colors:Window"]["DecorationHover"] == "41,121,255"     # #2979FF
    assert cp["Colors:Selection"]["BackgroundNormal"] == "41,121,255" # #2979FF
    assert cp["Colors:Selection"]["BackgroundAlternate"] == "124,77,255"  # #7C4DFF
    assert cp["Colors:Window"]["ForegroundNormal"] == "255,255,255"   # #FFFFFF
    assert cp["Colors:Window"]["ForegroundInactive"] == "184,216,255" # #B8D8FF
    assert cp["WM"]["inactiveBlend"] == "31,51,112"                   # #1F3370

    # 2. Verify Plasma desktoptheme metadata.json
    dt_meta = json.loads(
        (root / "plasma" / "desktoptheme" / "zethropol-neon-navy" / "metadata.json").read_text(encoding="utf-8")
    )
    assert dt_meta["KPackageStructure"] == "Plasma/Theme"
    assert dt_meta["KPlugin"]["Id"] == "zethropol-neon-navy"
    assert dt_meta["KPlugin"]["Name"] == "Zethropol Neon Lacivert"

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
    required_qss_tokens = [
        "#050818",
        "#0A1030",
        "#131C4A",
        "#1F3370",
        "#00E5FF",
        "#2979FF",
        "#7C4DFF",
        "#FFFFFF",
        "#B8D8FF",
        "rgba(255, 255, 255, 0.50)",
        "rgba(255, 255, 255, 0.85)",
        "stop:0 #00E5FF, stop:1 #2979FF",
        "stop:0 #2979FF, stop:1 #7C4DFF",
        "stop:0 #131C4A, stop:1 #0A1030",
    ]
    for token in required_qss_tokens:
        assert token in qss, f"Missing required QSS token: {token}"

    # 5. Verify Kvantum config palette
    kv = (root / "kvantum" / "ZethropolNeonNavy" / "ZethropolNeonNavy.kvconfig").read_text(encoding="utf-8")
    for token in [
        "window.color=#050818",
        "base.color=#0A1030",
        "button.color=#131C4A",
        "light.color=#1F3370",
        "highlight.color=#2979FF",
        "link.color=#00E5FF",
        "link.visited.color=#7C4DFF",
        "text.color=#FFFFFF",
        "disabled.text.color=#B8D8FF",
    ]:
        assert token in kv, f"Missing required Kvantum token: {token}"

    print("All Zethropol Neon Navy theme palette, metadata, QSS, and Kvantum checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
