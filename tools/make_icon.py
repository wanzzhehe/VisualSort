#!/usr/bin/env python3
"""Generates resources/app.ico without any third-party imaging library.

The icon is a rounded indigo tile with four white bars and a small cyan cap,
matching the in-app logo. Each size is rendered analytically with 4x supersampling
and embedded as a PNG inside a standard ICO container.
"""
import math
import os
import struct
import zlib

SIZES = [16, 24, 32, 48, 64, 128, 256]


def clamp(v, lo=0.0, hi=1.0):
    return max(lo, min(hi, v))


def smoothstep(edge0, edge1, x):
    if edge0 == edge1:
        return 0.0 if x < edge0 else 1.0
    t = clamp((x - edge0) / (edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def rounded_box_sdf(px, py, hx, hy, r):
    """Signed distance to a rounded box centred on the origin (negative inside)."""
    qx = abs(px) - (hx - r)
    qy = abs(py) - (hy - r)
    ox = max(qx, 0.0)
    oy = max(qy, 0.0)
    return math.hypot(ox, oy) + min(max(qx, qy), 0.0) - r


def coverage(distance, px_size):
    # Antialiased coverage across roughly one output pixel.
    return clamp(0.5 - distance / px_size)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(len(a)))


def sample(u, v):
    """Returns RGBA in [0,1] for normalised coordinates u,v in [-1,1]."""
    # Tile: rounded square, 0.90 half-extent, generous corner radius.
    tile_d = rounded_box_sdf(u, v, 0.90, 0.90, 0.42)
    if tile_d > 0.08:
        return (0.0, 0.0, 0.0, 0.0)

    tile_a = coverage(tile_d, 0.025)
    # Diagonal gradient from periwinkle (top-left) to deep blue (bottom-right).
    t = clamp((u + v + 1.8) / 3.6)
    top = (0.50, 0.61, 1.0)      # #7F9BFF
    bottom = (0.22, 0.34, 0.91)  # #3857E8
    col = mix(top, bottom, t)

    # Soft top-left highlight.
    hi = clamp(1.0 - math.hypot(u + 0.45, v + 0.5) / 1.1)
    col = mix(col, (1.0, 1.0, 1.0), 0.16 * hi * hi)

    # Subtle inner border.
    border = coverage(abs(tile_d + 0.035) - 0.018, 0.025)
    col = mix(col, (1.0, 1.0, 1.0), 0.20 * border)

    # Bars: fractions of the tile coordinate system.
    bars = [
        (-0.60, -0.08, 0.30, 0.24),   # x0, x1, top, bottom
        (-0.25, 0.06, 0.56, 0.24),
        (0.10, 0.30, 0.74, 0.24),
        (0.42, 0.52, 0.46, 0.24),
    ]
    # Recompute with symmetric positions/heights that look good at 16px.
    bars = [
        (-0.52, -0.27, 0.04, 0.56),
        (-0.19, 0.06, -0.22, 0.56),
        (0.14, 0.39, -0.50, 0.56),
        (0.47, 0.62, -0.16, 0.56),
    ]
    bar_alpha = 0.0
    for x0, x1, y0, y1 in bars:
        cx = (x0 + x1) * 0.5
        cy = (y0 + y1) * 0.5
        hx = (x1 - x0) * 0.5
        hy = (y1 - y0) * 0.5
        d = rounded_box_sdf(u - cx, v - cy, hx, hy, 0.075)
        bar_alpha = max(bar_alpha, coverage(d, 0.025))
    bar_col = mix((0.93, 0.96, 1.0), (1.0, 1.0, 1.0), clamp(1.0 - (v + 0.5)))
    col = mix(col, bar_col, bar_alpha * 0.97)

    # Small cyan cap on the tallest bar for a bit of colour.
    cap_d = rounded_box_sdf(u - 0.265, v + 0.47, 0.125, 0.055, 0.055)
    cap_a = coverage(cap_d, 0.025)
    cap_col = mix((0.45, 0.89, 1.0), (0.30, 0.75, 1.0), clamp((u + 0.4) / 0.8))
    col = mix(col, cap_col, cap_a * 0.95)

    return (col[0], col[1], col[2], tile_a)


def render(size):
    ss = 4
    rows = []
    inv = 2.0 / (size * ss)
    # Tile nearly fills the canvas for small sizes; a tiny margin avoids clipping AA.
    margin = 0.965
    for y in range(size):
        row = bytearray()
        for x in range(size):
            r = g = b = a = 0.0
            for sy in range(ss):
                for sx in range(ss):
                    px = (x * ss + sx + 0.5) * inv - 1.0
                    py = (y * ss + sy + 0.5) * inv - 1.0
                    rr, gg, bb, aa = sample(px / margin, py / margin)
                    r += rr * aa
                    g += gg * aa
                    b += bb * aa
                    a += aa
            n = ss * ss
            a /= n
            if a > 1e-6:
                r /= a * n
                g /= a * n
                b /= a * n
            row += bytes((
                int(clamp(r) * 255 + 0.5),
                int(clamp(g) * 255 + 0.5),
                int(clamp(b) * 255 + 0.5),
                int(clamp(a) * 255 + 0.5),
            ))
        rows.append(bytes(row))
    return rows


def png_bytes(size, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + row for row in rows)
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_path = os.path.join(root, "resources", "app.ico")
    images = []
    for size in SIZES:
        png = png_bytes(size, render(size))
        images.append((size, png))
        print(f"rendered {size}x{size} ({len(png)} bytes)")

    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    data = b""
    for size, png in images:
        w = 0 if size >= 256 else size
        entries += struct.pack("<BBBBHHII", w, w, 0, 0, 1, 32, len(png), offset)
        data += png
        offset += len(png)
    with open(out_path, "wb") as f:
        f.write(header + entries + data)
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main()
