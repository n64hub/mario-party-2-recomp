"""Draws the pictures patches/online.c shows in Mario Land and writes them to patches/online_art.h: the Online cloud on
the sign, its globe as the cursor lights it up, and Toad's thought of it. All of it is drawn here, none is the game's.

    py -3 tools/online_art.py [preview.png]        (needs numpy and Pillow)
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

S = 8  # drawn this many times larger, then averaged
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "patches", "online_art.h")
rng = np.random.default_rng(2)


def grid(w, h):
    y, x = np.mgrid[0 : h * S, 0 : w * S]
    return (x + 0.5) / S, (y + 0.5) / S


def down(a, w, h):
    return a.reshape(h, S, w, S, -1).mean(axis=(1, 3))


def blur(a, r):
    s = r * S
    k = np.arange(-int(3 * s), int(3 * s) + 1)
    k = np.exp(-(k**2) / (2 * s * s))
    k /= k.sum()
    for axis in (0, 1):
        a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, len(k) // 2, mode="edge"), k, "valid"), axis, a)
    return a


# ---- the cloud: carved wood, lit from the top left, its symbol burnt in ----
CW, CH = 64, 48
GLOBE_AT = (32.0, 25.5)
GLOBE_R = 11.0


def globe_lines(x, y, r, thick):
    """How much of a globe's drawing (its rim, equator, two parallels and meridians) is at x, y from its middle."""
    d = np.hypot(x, y)
    on = np.abs(d - (r - thick / 2)) < thick / 2
    inside = d < r - thick / 2
    on |= inside & (np.abs(x) < thick * 0.42)
    on |= inside & (np.abs(y) < thick * 0.42)
    e = np.hypot(x / 0.52, y)
    on |= inside & (np.abs(e - (r - thick / 2)) < thick * 0.62)
    for s in (-1, 1):
        lat = s * r * 0.52
        on |= inside & (np.abs(y - lat + s * (x / r) ** 2 * 1.6) < thick * 0.38)
    return on


def cloud():
    x, y = grid(CW, CH)
    puffs = [(27, 15, 12), (44, 19, 11), (15, 26, 12), (50, 28, 11), (31, 34, 11), (20, 32, 10), (43, 32, 11), (32, 25, 14)]
    shape = np.zeros_like(x, bool)
    for cx, cy, r in puffs:
        shape |= np.hypot(x - cx, y - cy) < r
    soft = blur(shape * 1.0, 1.7)
    gy, gx = np.gradient(soft, 1.0 / S)
    light = gx * 0.45 + gy * 0.9  # the edges facing the top left, where the shape begins, are lit
    wood = np.array([229, 205, 178.0])
    grain = np.zeros((CH * S,))
    rows = rng.normal(0, 1, CH)
    rows = np.convolve(rows, [0.25, 0.5, 0.25], "same")
    grain = np.repeat(rows, S)[:, None] + 0.35 * np.sin(x * 0.35 + np.repeat(rows, S)[:, None] * 3)
    c = wood + grain[..., None] * np.array([7, 8, 8.0])
    up = np.clip(light * 9, 0, 1)[..., None]
    down_ = np.clip(-light * 7, 0, 1)[..., None]
    c = c * (1 - up) + np.array([255, 253, 246.0]) * up
    c = c * (1 - down_) + np.array([66, 78, 84.0]) * down_
    gx_, gy_ = x - GLOBE_AT[0], y - GLOBE_AT[1]
    lines = blur(globe_lines(gx_, gy_, GLOBE_R, 2.1) * 1.0, 0.12)[..., None]
    halo = blur(globe_lines(gx_, gy_, GLOBE_R, 2.1) * 1.0, 0.7)[..., None]
    c = c * (1 - halo * 0.35) + np.array([238, 172, 122.0]) * halo * 0.35
    c = c * (1 - lines) + np.array([150, 88, 44.0]) * lines
    px = down(np.dstack([c * shape[..., None], shape * 1.0]), CW, CH)
    a = px[..., 3:4]
    rgb = px[..., :3] / np.maximum(a, 1e-3)
    burn = down(lines, CW, CH)
    rgb += rng.normal(0, 1, (CH, CW, 1)) * (1.5 + 11 * burn)
    return np.dstack([rgb, a[..., 0]])


def globe_lit():
    """The globe alone, white: the game's own colours for the symbol under the cursor go over it."""
    x, y = grid(CW, CH)
    on = globe_lines(x - GLOBE_AT[0], y - GLOBE_AT[1], GLOBE_R + 0.4, 2.7)
    a = down((on * 1.0)[..., None], CW, CH)[..., 0]
    return np.dstack([np.full((CH, CW, 3), 255.0), a])


# ---- Toad's thought: the earth, with lines between places on it ----
TW, TH = 64, 48
LAND = [  # (longitude, latitude) outlines, by hand
    [(-165, 65), (-125, 70), (-85, 70), (-60, 55), (-68, 45), (-80, 27), (-97, 27), (-105, 20), (-85, 12), (-80, 8), (-97, 15), (-115, 30), (-125, 45), (-140, 60)],
    [(-55, 60), (-22, 70), (-30, 83), (-60, 80)],
    [(-80, 8), (-60, 10), (-35, -7), (-40, -22), (-58, -36), (-68, -54), (-74, -45), (-70, -18), (-81, -5)],
    [(-17, 15), (-8, 34), (10, 37), (32, 31), (43, 12), (51, 11), (40, -12), (33, -27), (20, -35), (12, -17), (9, 4), (-8, 5)],
    [(-9, 37), (-9, 43), (-2, 48), (8, 54), (6, 60), (20, 70), (60, 69), (105, 77), (170, 69), (160, 60), (140, 52), (122, 38), (121, 28), (107, 18), (104, 2), (98, 16), (88, 22), (78, 8), (71, 22), (57, 26), (56, 18), (44, 13), (35, 30), (27, 38), (12, 45)],
    [(114, -22), (131, -12), (142, -11), (153, -28), (146, -39), (130, -32), (115, -34)],
    [(-5, 50), (1, 52), (-3, 58), (-6, 56)],
    [(131, 32), (141, 37), (143, 44), (138, 37)],
]


def earth():
    mask = Image.new("L", (1440, 720))
    d = ImageDraw.Draw(mask)
    for ring in LAND:
        d.polygon([((lo + 180) * 4, (90 - la) * 4) for lo, la in ring], fill=255)
    mask = np.asarray(mask) > 127
    x, y = grid(TW, TH)
    cx, cy, r = 32.0, 24.0, 17.5
    c = np.zeros((TH * S, TW * S, 3))
    c[:] = np.array([8, 34, 132.0])
    c += (np.clip(1 - np.hypot(x - cx, y - cy) / 40, 0, 1) ** 1.5)[..., None] * np.array([30, 90, 120.0])
    for _ in range(26):
        sx, sy = rng.uniform(2, TW - 2), rng.uniform(2, TH - 2)
        c[np.hypot(x - sx, y - sy) < 0.55] = (225, 235, 255)
    glow = np.clip(1 - (np.hypot(x - cx, y - cy) - r) / 3.5, 0, 1)
    c += glow[..., None] * np.array([40, 90, 110.0])
    u, v = (x - cx) / r, (cy - y) / r
    inside = u * u + v * v < 1
    w = np.sqrt(np.clip(1 - u * u - v * v, 0, 1))
    tilt = math.radians(28)  # looked at from above the Atlantic
    vy = v * math.cos(tilt) + w * math.sin(tilt)
    vz = -v * math.sin(tilt) + w * math.cos(tilt)
    lat = np.degrees(np.arcsin(np.clip(vy, -1, 1)))
    lon = np.degrees(np.arctan2(u, vz)) - 32
    lon = (lon + 180) % 360 - 180
    land = mask[np.clip(((90 - lat) * 4).astype(int), 0, 719), np.clip(((lon + 180) * 4).astype(int), 0, 1439)]
    sea = np.array([38, 118, 232.0])
    green = np.array([70, 190, 62.0])
    ball = np.where(land[..., None], green, sea)
    ball = np.where((np.abs(lat) > 74)[..., None], np.array([240, 248, 255.0]), ball)
    shade = np.clip(0.42 + 0.75 * (-0.45 * u + 0.5 * v + 0.72 * w), 0.25, 1.15)
    ball = ball * shade[..., None]
    spot = np.clip((-0.45 * u + 0.5 * v + 0.74 * w - 0.93) * 9, 0, 1)
    ball += spot[..., None] * 90
    c = np.where(inside[..., None], ball, c)

    im = Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    spots = [(20.5, 23.5), (38.5, 17.5), (43.0, 31.0)]
    for i, j in ((0, 1), (1, 2), (0, 2)):
        (ax, ay), (bx, by) = spots[i], spots[j]
        mx, my = (ax + bx) / 2, (ay + by) / 2
        k = 0.35
        qx, qy = mx + (mx - cx) * k, my + (my - cy) * k - (3 if j == 1 else 0)
        pts = []
        for t in np.linspace(0, 1, 40):
            pts.append((((1 - t) ** 2 * ax + 2 * t * (1 - t) * qx + t * t * bx) * S,
                        ((1 - t) ** 2 * ay + 2 * t * (1 - t) * qy + t * t * by) * S))
        d.line(pts, fill=(255, 240, 120), width=int(1.1 * S), joint="curve")
    for (sx, sy), col in zip(spots, ((236, 44, 44), (255, 214, 40), (60, 220, 90))):
        d.ellipse([(sx - 2.5) * S, (sy - 2.5) * S, (sx + 2.5) * S, (sy + 2.5) * S], fill=(255, 255, 255))
        d.ellipse([(sx - 1.7) * S, (sy - 1.7) * S, (sx + 1.7) * S, (sy + 1.7) * S], fill=col)
    # As the game's thoughts are: rounded, and gone into the cloud's white at the edge.
    edge = (np.abs((x - TW / 2) / (TW / 2)) ** 3.5 + np.abs((y - TH / 2) / (TH / 2)) ** 3.5) ** (1 / 3.5)
    fade = np.clip((0.98 - edge) / 0.14, 0, 1)
    fade = (fade * fade * (3 - 2 * fade))[..., None]
    px = down(np.asarray(im).astype(float) * fade + 255 * (1 - fade), TW, TH)
    return np.dstack([px, np.ones((TH, TW))])


def texels(p):
    c = np.clip(np.round(p[..., :3] * 31 / 255), 0, 31).astype(int)
    a = (p[..., 3] >= 0.5).astype(int)
    v = (c[..., 0] << 11) | (c[..., 1] << 6) | (c[..., 2] << 1) | a
    return np.where(a == 1, v, 0)


def shown(v):
    f = lambda q: (q << 3) | (q >> 2)
    return np.dstack([f(v >> 11 & 31), f(v >> 6 & 31), f(v >> 1 & 31), (v & 1) * 255]).astype(np.uint8)


def main():
    pictures = [("online_cloud_texels", cloud()), ("online_globe_texels", globe_lit()), ("online_thought_texels", earth())]
    out = ["// Written by tools/online_art.py, which draws them: 5551 texels, 64 by 48.", ""]
    previews = []
    for name, p in pictures:
        v = texels(p)
        previews.append(Image.fromarray(shown(v), "RGBA"))
        out.append("static const u16 %s[64 * 48] = {" % name)
        flat = v.flatten()
        for i in range(0, len(flat), 16):
            out.append("    " + " ".join("0x%04X," % t for t in flat[i : i + 16]))
        out += ["};", ""]
    with open(OUT, "w", newline="\n") as f:
        f.write("\n".join(out[:-1]) + "\n")
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (64 * 6 * 3 + 40, 48 * 6 + 20), (60, 90, 170))
        for i, im in enumerate(previews):
            big = im.resize((64 * 6, 48 * 6), 0)
            sheet.paste(big, (10 + i * (64 * 6 + 10), 10), big)
        sheet.save(sys.argv[1])


main()
