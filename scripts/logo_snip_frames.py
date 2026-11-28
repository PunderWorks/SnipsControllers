#!/usr/bin/env python3
"""Generate the boot screen's snipping-logo frames.

Renders graphics/snips-logo.svg's two scissor halves separately, rotates
each about the pivot to close the scissors by a fraction, and writes every
frame as a 1-bit bitmap into a C++ header (row-major, MSB-first per byte,
the format FrameBuffer::drawBitmap() takes). All frames share one size and
origin, so the logo stays put while it snips.

The SVG uses only M/L/C/Z path commands and matrix() transforms; this
script handles exactly those (curves are flattened), so it needs only
Pillow, no SVG renderer.

Usage:
    python3 scripts/logo_snip_frames.py --height 56 \
        --out include/snips_logo_snip_frames.h [--preview out.png]
"""

import argparse
import math
import re
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

REPO = Path(__file__).resolve().parent.parent
SOURCE = REPO / "graphics" / "snips-logo.svg"
NS = {"svg": "http://www.w3.org/2000/svg"}

# Render scale for the full-size art before downscaling.
RENDER_SCALE = 0.25

# Pivot of the scissors in SVG canvas units: where the two halves' pivot
# diamonds sit (Layer1's at about (1438, 1895), Layer4's at about
# (1380, 1900)).
PIVOT = (1410.0, 1897.0)

# How far each half turns to fully close, in degrees. The solid blade
# (Layer1) sits about 34 degrees off the outlined one; 2 x 9 closes about
# half that gap, which reads clearly as a snip at 56 px without the
# handles running into each other.
CLOSE_DEG = 9.0

# Closed fraction per frame: rest, then two snips, then rest.
FRAMES = [0.0, 0.5, 1.0, 0.5, 0.0, 0.5, 1.0, 0.5, 0.0]

# Alpha at or above this, after scaling, counts as a lit pixel. Lower than
# the midpoint so the thin strokes survive the downscale.
ALPHA_THRESHOLD = 110


def parse_matrix(attr):
    if not attr:
        return (1, 0, 0, 1, 0, 0)
    m = re.match(r"matrix\(([^)]*)\)", attr)
    a, b, c, d, e, f = (float(v) for v in re.split(r"[ ,]+", m.group(1).strip()))
    return (a, b, c, d, e, f)


def compose(outer, inner):
    a1, b1, c1, d1, e1, f1 = outer
    a2, b2, c2, d2, e2, f2 = inner
    return (
        a1 * a2 + c1 * b2,
        b1 * a2 + d1 * b2,
        a1 * c2 + c1 * d2,
        b1 * c2 + d1 * d2,
        a1 * e2 + c1 * f2 + e1,
        b1 * e2 + d1 * f2 + f1,
    )


def apply(m, p):
    a, b, c, d, e, f = m
    return (a * p[0] + c * p[1] + e, b * p[0] + d * p[1] + f)


def subpaths(d):
    """Polygons (lists of points) for an M/L/C/Z path, curves flattened."""
    tokens = re.findall(r"[MLCZ]|-?\d*\.?\d+(?:e-?\d+)?", d)
    polys, cur, i, cmd = [], [], 0, None
    while i < len(tokens):
        t = tokens[i]
        if t in "MLCZ":
            cmd = t
            i += 1
            if cmd == "Z":
                if cur:
                    polys.append(cur)
                cur = []
            continue
        if cmd == "M":
            if cur:
                polys.append(cur)
            cur = [(float(tokens[i]), float(tokens[i + 1]))]
            i += 2
            cmd = "L"
        elif cmd == "L":
            cur.append((float(tokens[i]), float(tokens[i + 1])))
            i += 2
        elif cmd == "C":
            p0 = cur[-1]
            p1, p2, p3 = [
                (float(tokens[i + k]), float(tokens[i + k + 1])) for k in (0, 2, 4)
            ]
            for s in range(1, 9):
                u = s / 8
                cur.append(
                    tuple(
                        (1 - u) ** 3 * p0[j]
                        + 3 * (1 - u) ** 2 * u * p1[j]
                        + 3 * (1 - u) * u * u * p2[j]
                        + u ** 3 * p3[j]
                        for j in (0, 1)
                    )
                )
            i += 6
    if cur:
        polys.append(cur)
    return polys


def visible(path):
    style = path.get("style", "")
    return "fill-opacity:0" not in style.replace(" ", "")


def halves():
    """Each half as a list of paths; a path is a list of polygons filled
    even-odd (so a diamond outline keeps its hole). Separate paths are
    merged, not cut out of each other."""
    root = ET.parse(SOURCE).getroot()
    a, b = [], []

    def walk(node, m, out):
        m = compose(m, parse_matrix(node.get("transform")))
        for child in node:
            tag = child.tag.split("}")[1]
            if tag == "g":
                walk(child, m, out)
            elif tag == "path" and visible(child):
                out.append(
                    [[apply(m, p) for p in poly] for poly in subpaths(child.get("d"))]
                )

    groups = [g for g in root if g.tag.endswith("g")]
    # groups[0]: Layer1 (solid tilted blade). groups[1]: Layer4 (outlined
    # blade). groups[2]: Layer3 (handles: first child the filled one on the
    # solid blade's arm, second the outlined diamond on the other).
    walk(groups[0], (1, 0, 0, 1, 0, 0), a)
    walk(groups[1], (1, 0, 0, 1, 0, 0), b)
    layer3 = groups[2]
    m3 = parse_matrix(layer3.get("transform"))
    handles = [g for g in layer3 if g.tag.endswith("g")]
    walk_single(handles[0], m3, a)
    walk_single(handles[1], m3, b)
    return a, b


def walk_single(node, m, out):
    m = compose(m, parse_matrix(node.get("transform")))
    for child in node:
        if child.tag.endswith("path") and visible(child):
            out.append(
                [[apply(m, p) for p in poly] for poly in subpaths(child.get("d"))]
            )


def rotate(points, deg):
    r = math.radians(deg)
    cx, cy = PIVOT
    cs, sn = math.cos(r), math.sin(r)
    return [
        (cx + (x - cx) * cs - (y - cy) * sn, cy + (x - cx) * sn + (y - cy) * cs)
        for x, y in points
    ]


def render(polys_a, polys_b, closed, size):
    """Alpha mask of the logo, `closed` (0..1) of the way shut."""
    w, h = size
    mask = Image.new("1", (w, h), 0)
    # Image y grows down, so a positive angle turns clockwise on screen.
    # The solid blade points up-right: it turns counterclockwise to close,
    # the outlined (vertical) one clockwise.
    for paths, deg in ((polys_a, -CLOSE_DEG * closed), (polys_b, CLOSE_DEG * closed)):
        for path in paths:
            filled = Image.new("1", (w, h), 0)
            for poly in path:
                layer = Image.new("1", (w, h), 0)
                pts = [(x * RENDER_SCALE, y * RENDER_SCALE) for x, y in rotate(poly, deg)]
                ImageDraw.Draw(layer).polygon(pts, fill=1)
                filled = ImageChops.logical_xor(filled, layer)
            mask = ImageChops.logical_or(mask, filled)
    return mask.convert("L")


def frames(height):
    a, b = halves()
    size = (round(2847 * RENDER_SCALE), round(3823 * RENDER_SCALE))
    masks = [render(a, b, c, size) for c in FRAMES]
    # One crop box for every frame, so the logo doesn't shift.
    box = None
    for m in masks:
        bb = m.getbbox()
        box = bb if box is None else (
            min(box[0], bb[0]), min(box[1], bb[1]), max(box[2], bb[2]), max(box[3], bb[3])
        )
    width = round((box[2] - box[0]) * height / (box[3] - box[1]))
    out = []
    for m in masks:
        scaled = m.crop(box).resize((width, height), Image.LANCZOS)
        out.append(
            [[scaled.getpixel((x, y)) >= ALPHA_THRESHOLD for x in range(width)]
             for y in range(height)]
        )
    return out


def pack(rows):
    width = len(rows[0])
    byte_width = (width + 7) // 8
    data = []
    for row in rows:
        for bt in range(byte_width):
            value = 0
            for bit in range(8):
                x = bt * 8 + bit
                if x < width and row[x]:
                    value |= 0x80 >> bit
            data.append(f"0x{value:02x}")
    return data


def header(all_rows, height):
    width = len(all_rows[0][0])
    blocks = []
    for i, rows in enumerate(all_rows):
        data = pack(rows)
        lines = [", ".join(data[j : j + 12]) + "," for j in range(0, len(data), 12)]
        body = "\n".join("        " + line for line in lines)
        blocks.append(f"    {{  // frame {i}: {FRAMES[i]:.0%} closed\n{body}\n    }},")
    return f"""#pragma once

#include <cstdint>

// Generated by scripts/logo_snip_frames.py --height {height}; do not edit by
// hand. The Snips logo snipping twice for the boot screen (boot_screen.h):
// graphics/snips-logo.svg's two scissor halves turned about the pivot,
// {len(all_rows)} frames from open to closed and back. Every frame has the same size
// and origin. Row-major, MSB-first per byte, the format
// FrameBuffer::drawBitmap() takes.
namespace SnipsLogoSnip {{

constexpr int kWidth = {width};
constexpr int kHeight = {height};
constexpr int kByteWidth = (kWidth + 7) / 8;
constexpr int kFrameCount = {len(all_rows)};

constexpr uint8_t kFrames[kFrameCount][kByteWidth * kHeight] = {{
{chr(10).join(blocks)}
}};

}}  // namespace SnipsLogoSnip
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--height", type=int, default=56)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--preview", type=Path, help="also write a PNG strip")
    args = parser.parse_args()
    all_rows = frames(args.height)
    args.out.write_text(header(all_rows, args.height))
    if args.preview:
        w, h = len(all_rows[0][0]), args.height
        strip = Image.new("L", ((w + 4) * len(all_rows), h), 0)
        for i, rows in enumerate(all_rows):
            for y in range(h):
                for x in range(w):
                    if rows[y][x]:
                        strip.putpixel((i * (w + 4) + x, y), 255)
        strip.resize((strip.width * 4, strip.height * 4), Image.NEAREST).save(args.preview)


if __name__ == "__main__":
    main()
