#!/usr/bin/env python3
"""Copy the walle-s3cam board into a xiaozhi-esp32 checkout and register it.

Usage: python scripts/apply_board.py <path-to-xiaozhi-esp32>

Safe to run more than once: entries that already exist are left alone.
"""
import shutil
import sys
from pathlib import Path

BOARD = "walle-s3cam"
KCONFIG_SYMBOL = "BOARD_TYPE_WALLE_S3CAM"
ANCHOR_KCONFIG = "    config BOARD_TYPE_BREAD_COMPACT_WIFI_CAM\n"
ANCHOR_CMAKE = "elseif(CONFIG_BOARD_TYPE_BREAD_COMPACT_WIFI_CAM)\n"

KCONFIG_ENTRY = f"""    config {KCONFIG_SYMBOL}
        bool "Wall-E S3 CAM (N16R8 + OV3660 + L298N mini)"
        depends on IDF_TARGET_ESP32S3
"""

CMAKE_ENTRY = f"""elseif(CONFIG_{KCONFIG_SYMBOL})
    set(BOARD_DIR "{BOARD}")
    set(BUILTIN_TEXT_FONT font_noto_sans_basic_16_4)
    set(BUILTIN_ICON_FONT font_material_symbols_16_4)
    set(DEFAULT_EMOJI_COLLECTION noto-color-emoji_64)
"""


def insert_before(path: Path, anchor: str, entry: str, marker: str) -> None:
    text = path.read_text(encoding="utf-8")
    if marker in text:
        print(f"[skip] {path.name}: {marker} already present")
        return
    if text.count(anchor) != 1:
        sys.exit(f"[error] {path}: anchor not found exactly once: {anchor.strip()}")
    path.write_text(text.replace(anchor, entry + anchor), encoding="utf-8")
    print(f"[ok]   {path.name}: added {marker}")


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    xz = Path(sys.argv[1]).resolve()
    src = Path(__file__).resolve().parent.parent / "board" / BOARD
    dst = xz / "main" / "boards" / BOARD
    if not (xz / "main" / "Kconfig.projbuild").exists():
        sys.exit(f"[error] {xz} does not look like a xiaozhi-esp32 checkout")

    if dst.exists():
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    print(f"[ok]   copied board files to {dst}")

    insert_before(xz / "main" / "Kconfig.projbuild", ANCHOR_KCONFIG, KCONFIG_ENTRY, KCONFIG_SYMBOL)
    insert_before(xz / "main" / "CMakeLists.txt", ANCHOR_CMAKE, CMAKE_ENTRY, f"CONFIG_{KCONFIG_SYMBOL}")


if __name__ == "__main__":
    main()
