#!/usr/bin/env python3
"""Compile and run export_oled_screens.cpp to generate pixel-accurate 128x64
OLED PNG screenshots into docs/images/ and (optionally) a JSON frame bundle.

Uses only Python stdlib (no Pillow required).
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PURE_SOURCES = [
    "src/frame_buffer.cpp",
    "src/status_font.cpp",
    "src/logo_card.cpp",
    "src/crt_transition.cpp",
    "src/boot_screen.cpp",
    "src/shutdown_screen.cpp",
    "src/status_screen.cpp",
    "src/screen.cpp",
    "src/menu.cpp",
    "src/calibration.cpp",
    "src/power_management.cpp",
    "src/brightness_level.cpp",
    "src/droid_store.cpp",
    "src/droid_switcher.cpp",
    "src/droid_link.cpp",
    "src/droid_scan.cpp",
    "src/text_entry.cpp",
    "src/hex_field.cpp",
    "src/pan_id.cpp",
    "src/link_key.cpp",
    "src/mac_address.cpp",
    "src/diagnostics_screen.cpp",
    "src/diagnostics_log.cpp",
    "src/input_test_screens.cpp",
    "src/motion_test.cpp",
    "src/low_battery.cpp",
    "src/battery_status.cpp",
    "src/packet.cpp",
    "src/xbee_status.cpp",
    "src/buttons.cpp",
    "src/imu.cpp",
]

OLED_BG = (11, 14, 20)     # #0b0e14
OLED_FG = (230, 244, 255)  # #e6f4ff
SCALE = 4


def write_png(path: Path, frame_b64: str, width: int = 128, height: int = 64,
              scale: int = SCALE) -> None:
    raw_bits = base64.b64decode(frame_b64)
    stride = width // 8
    out_w = width * scale
    out_h = height * scale

    bg_bytes = bytes(OLED_BG)
    fg_bytes = bytes(OLED_FG)
    rows = bytearray()
    for y in range(height):
        row_pixels = bytearray()
        row_offset = y * stride
        for x in range(width):
            on = (raw_bits[row_offset + (x >> 3)] & (0x80 >> (x & 7))) != 0
            row_pixels.extend((fg_bytes if on else bg_bytes) * scale)
        for _ in range(scale):
            rows.append(0)  # filter type 0 (None)
            rows.extend(row_pixels)

    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    ihdr = struct.pack(">IIBBBBB", out_w, out_h, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(rows), level=9)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def compile_and_run() -> dict:
    cxx = os.environ.get("CXX", "c++")
    with tempfile.TemporaryDirectory() as tmp:
        bin_path = Path(tmp) / "export_oled_screens"
        cmd = [
            cxx,
            "-std=c++17",
            "-O2",
            "-I",
            str(ROOT / "include"),
            str(ROOT / "scripts/export_oled_screens.cpp"),
            *(str(ROOT / src) for src in PURE_SOURCES),
            "-o",
            str(bin_path),
        ]
        subprocess.run(cmd, check=True)
        res = subprocess.run([str(bin_path)], check=True, capture_output=True, text=True)
        return json.loads(res.stdout)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--images-dir",
        type=Path,
        default=ROOT / "docs/images",
        help="Directory to write OLED PNG screenshots into",
    )
    parser.add_argument(
        "--json",
        type=Path,
        default=None,
        help="Optional path to write the full JSON frame bundle",
    )
    args = parser.parse_args()

    bundle = compile_and_run()
    width = bundle["width"]
    height = bundle["height"]

    # Resting boot frame (just before snips end / last frame), shutdown card (frame 0)
    boot_frames = bundle["boot"]
    shutdown_frames = bundle["shutdown"]
    menu = bundle["menu"]
    status = bundle["status"]
    alerts = bundle["alerts"]

    screenshots = {
        "oled-boot.png": boot_frames[-1]["frame"],
        "oled-shutdown.png": shutdown_frames[0]["frame"],
        "oled-status-bars.png": status["status_bars"]["connected"],
        "oled-status-throttle.png": status["throttle_first"]["connected"],
        "oled-status-side-gauges.png": status["side_gauges"]["connected"],
        "oled-status-logo.png": status["logo"]["connected"],
        "oled-status-searching.png": status["status_bars"]["searching"],
        "oled-status-estop.png": status["status_bars"]["estop_solid"],
        "oled-status-sequence.png": status["status_bars"]["sequence"],
        "oled-menu-main.png": menu["main_0"],
        "oled-diagnostics-session.png": menu["diagnostics_0"],
        "oled-battery-status.png": menu["battery_status"],
        "oled-low-battery.png": alerts["low_battery_countdown"][0]["frame"],
    }

    for filename, frame_b64 in screenshots.items():
        write_png(args.images_dir / filename, frame_b64, width=width, height=height)

    if args.json is not None:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(bundle, separators=(",", ":")) + "\n")
        print(f"Wrote frame bundle to {args.json}")

    print(f"Wrote {len(screenshots)} OLED screenshots to {args.images_dir}")


if __name__ == "__main__":
    main()
