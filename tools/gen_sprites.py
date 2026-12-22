#!/usr/bin/env python3
"""Generates the original sprite, decal and HUD textures used by the game.

Writes XPM files into texture/ (transparent pixels use the XPM 'None'
colour). The robot is a small box model rendered from 8 directions by a
tiny ray tracer, so that the 8 frames are consistent with each other.

    python3 tools/gen_sprites.py
"""

import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "texture")
XPM_CHARS = [c for c in map(chr, range(33, 127)) if c not in '"\\']
MAX_COLORS = 80


def write_xpm(img, name):
    """Writes an RGBA image as XPM, alpha < 128 becoming 'None'."""
    img = img.convert("RGBA")
    w, h = img.size
    alpha = img.getchannel("A")
    rgb = Image.new("RGB", img.size, (0, 0, 0))
    rgb.paste(img, mask=alpha)
    pal_img = rgb.quantize(colors=MAX_COLORS, method=Image.Quantize.MEDIANCUT)
    palette = pal_img.getpalette()
    flat = getattr(pal_img, "get_flattened_data", pal_img.getdata)()
    used = sorted(set(flat))
    char_of = {idx: XPM_CHARS[i] for i, idx in enumerate(used)}
    rows = []
    a_px = alpha.load()
    p_px = pal_img.load()
    for y in range(h):
        rows.append("".join(" " if a_px[x, y] < 128 else char_of[p_px[x, y]]
                            for x in range(w)))
    lines = [f"{w} {h} {len(used) + 1} 1", "  c None"]
    for idx in used:
        r, g, b = palette[idx * 3:idx * 3 + 3]
        lines.append(f"{char_of[idx]} c #{r:02X}{g:02X}{b:02X}")
    lines += rows
    path = os.path.join(OUT, name + ".xpm")
    with open(path, "w") as f:
        f.write("/* XPM */\nstatic char *%s[] = {\n" % name)
        f.write(",\n".join('"%s"' % line for line in lines))
        f.write("\n};\n")
    print("wrote", os.path.relpath(path))


# --------------------------------------------------------------------------
# Robot: box model, ray traced from 8 directions.
# Model space: x forward (the way the robot faces), y left, z up.

ROBOT = [
    # (min corner, max corner, colour, emissive)
    ((-0.20, 0.08, 0.00), (0.28, 0.30, 0.12), (0.22, 0.24, 0.27), False),
    ((-0.20, -0.30, 0.00), (0.28, -0.08, 0.12), (0.22, 0.24, 0.27), False),
    ((-0.14, 0.10, 0.12), (0.14, 0.27, 0.72), (0.30, 0.33, 0.37), False),
    ((-0.14, -0.27, 0.12), (0.14, -0.10, 0.72), (0.30, 0.33, 0.37), False),
    ((-0.20, -0.32, 0.70), (0.20, 0.32, 0.86), (0.25, 0.27, 0.30), False),
    ((-0.25, -0.38, 0.86), (0.25, 0.38, 1.50), (0.33, 0.45, 0.62), False),
    ((0.25, -0.10, 1.18), (0.27, 0.10, 1.34), (0.30, 0.95, 1.00), True),
    ((-0.40, -0.26, 1.00), (-0.25, 0.26, 1.44), (0.20, 0.22, 0.25), False),
    ((-0.08, -0.08, 1.50), (0.08, 0.08, 1.56), (0.25, 0.27, 0.30), False),
    ((-0.20, -0.20, 1.56), (0.20, 0.20, 1.90), (0.72, 0.75, 0.78), False),
    ((0.20, -0.15, 1.68), (0.23, 0.15, 1.78), (1.00, 0.20, 0.15), True),
    ((-0.10, 0.38, 0.92), (0.10, 0.52, 1.46), (0.30, 0.40, 0.55), False),
    ((-0.10, -0.52, 0.92), (0.10, -0.38, 1.46), (0.30, 0.40, 0.55), False),
    ((0.00, -0.53, 1.00), (0.55, -0.37, 1.13), (0.18, 0.19, 0.21), False),
    ((0.55, -0.50, 1.03), (0.58, -0.40, 1.10), (1.00, 0.55, 0.10), True),
    ((-0.03, 0.10, 1.90), (0.03, 0.16, 2.08), (0.40, 0.42, 0.45), False),
    ((-0.04, 0.09, 2.08), (0.04, 0.17, 2.13), (1.00, 0.90, 0.20), True),
]

ROBOT_W, ROBOT_H = 64, 92
ROBOT_HALF_WIDTH = 0.75
ROBOT_TOP = ROBOT_HALF_WIDTH * 2 * ROBOT_H / ROBOT_W


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def norm(a):
    n = math.sqrt(dot(a, a))
    return (a[0] / n, a[1] / n, a[2] / n)


def hit_box(o, d, box):
    lo, hi = box[0], box[1]
    tmin, tmax, axis, sign = -1e9, 1e9, 0, 1
    for i in range(3):
        if abs(d[i]) < 1e-12:
            if o[i] < lo[i] or o[i] > hi[i]:
                return None
            continue
        t1 = (lo[i] - o[i]) / d[i]
        t2 = (hi[i] - o[i]) / d[i]
        s = -1
        if t1 > t2:
            t1, t2, s = t2, t1, 1
        if t1 > tmin:
            tmin, axis, sign = t1, i, s
        tmax = min(tmax, t2)
        if tmin > tmax:
            return None
    if tmax < 0:
        return None
    n = [0, 0, 0]
    n[axis] = sign
    return tmin, tuple(n)


def render_robot(frame):
    # Frame k shows the robot seen from k * 45 degrees clockwise (on the map,
    # y down) from its facing direction: frame 2 shows its right side.
    phi = -frame * math.pi / 4
    view = (math.cos(phi), math.sin(phi), 0.0)
    d = (-view[0], -view[1], 0.0)
    right = (d[1], -d[0], 0.0)
    light = norm((view[0] * 0.6 - right[0] * 0.5, view[1] * 0.6 - right[1] * 0.5, 0.8))
    img = Image.new("RGBA", (ROBOT_W, ROBOT_H), (0, 0, 0, 0))
    px = img.load()
    ss = 2
    for y in range(ROBOT_H):
        for x in range(ROBOT_W):
            acc = [0.0, 0.0, 0.0]
            cover = 0
            for sy in range(ss):
                for sx in range(ss):
                    u = ((x + (sx + 0.5) / ss) / ROBOT_W * 2 - 1) * ROBOT_HALF_WIDTH
                    v = ROBOT_TOP * (1 - (y + (sy + 0.5) / ss) / ROBOT_H)
                    o = (view[0] * 5 + right[0] * u, view[1] * 5 + right[1] * u, v)
                    best = None
                    for box in ROBOT:
                        h = hit_box(o, d, box)
                        if h and (best is None or h[0] < best[0][0]):
                            best = (h, box)
                    if not best:
                        continue
                    cover += 1
                    (_, n), box = best
                    shade = 1.0 if box[3] else 0.35 + 0.75 * max(0.0, dot(n, light))
                    for i in range(3):
                        acc[i] += min(1.0, box[2][i] * shade)
            if cover * 2 >= ss * ss:
                px[x, y] = tuple(int(255 * c / cover) for c in acc) + (255,)
    return img


# --------------------------------------------------------------------------
# Flat sprites, drawn with PIL.

def canvas(w, h):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def medkit():
    img, d = canvas(64, 64)
    d.rounded_rectangle((6, 22, 58, 62), 6, fill=(225, 228, 232), outline=(120, 125, 130), width=2)
    d.rectangle((8, 54, 56, 60), fill=(185, 188, 192))
    d.rectangle((26, 1 + 26, 38, 57), fill=(200, 30, 35))
    d.rectangle((17, 36, 47, 48), fill=(200, 30, 35))
    d.rectangle((24, 16, 40, 22), fill=(90, 95, 100))
    return img


def ammo():
    img, d = canvas(64, 64)
    for i, x in enumerate((16, 28, 40)):
        d.rectangle((x, 14 + i % 2 * 2, x + 7, 34), fill=(205, 160, 60))
        d.polygon([(x, 14 + i % 2 * 2), (x + 7, 14 + i % 2 * 2), (x + 3, 6 + i % 2 * 2)], fill=(180, 120, 50))
    d.rectangle((8, 30, 56, 62), fill=(85, 95, 55), outline=(50, 55, 30), width=2)
    d.rectangle((8, 40, 56, 46), fill=(215, 190, 40))
    return img


def key(color):
    img, d = canvas(64, 64)
    dark = tuple(int(c * 0.55) for c in color)
    d.ellipse((6, 22, 30, 46), outline=color, width=6)
    d.rectangle((28, 31, 58, 37), fill=color)
    d.rectangle((44, 37, 49, 46), fill=color)
    d.rectangle((52, 37, 57, 43), fill=color)
    d.line((30, 32, 57, 32), fill=tuple(min(255, c + 70) for c in color), width=1)
    d.ellipse((12, 28, 24, 40), outline=dark, width=1)
    return img


def chip():
    img, d = canvas(64, 64)
    pts = [(32 + 22 * math.cos(a), 34 + 22 * math.sin(a))
           for a in [math.pi / 8 + k * math.pi / 4 for k in range(8)]]
    d.polygon(pts, fill=(230, 185, 50), outline=(150, 110, 20))
    d.rectangle((24, 26, 40, 42), fill=(40, 120, 70), outline=(20, 70, 40))
    for k in range(3):
        d.line((20, 28 + k * 6, 24, 28 + k * 6), fill=(150, 110, 20), width=2)
        d.line((40, 28 + k * 6, 44, 28 + k * 6), fill=(150, 110, 20), width=2)
    return img


def crate():
    img, d = canvas(64, 64)
    d.rectangle((0, 0, 63, 63), fill=(150, 105, 60))
    for y in range(0, 64, 16):
        d.line((0, y, 63, y), fill=(115, 78, 42), width=1)
    d.rectangle((0, 0, 63, 63), outline=(90, 60, 30), width=5)
    d.line((4, 4, 59, 59), fill=(105, 70, 38), width=6)
    d.line((59, 4, 4, 59), fill=(105, 70, 38), width=6)
    return img


def barrel():
    img, d = canvas(64, 80)
    d.rounded_rectangle((8, 4, 56, 79), 8, fill=(70, 95, 120), outline=(40, 55, 70), width=2)
    for y in (18, 60):
        d.rectangle((8, y, 56, y + 3), fill=(45, 60, 75))
    for k in range(6):
        d.polygon([(8 + k * 10, 34), (14 + k * 10, 34), (8 + k * 10, 46), (2 + k * 10, 46)], fill=(230, 190, 30))
    d.rectangle((0, 30, 7, 50), fill=(0, 0, 0, 0))
    d.rectangle((57, 30, 63, 50), fill=(0, 0, 0, 0))
    d.line((16, 8, 16, 75), fill=(110, 140, 165), width=3)
    return img


def lamp():
    img, d = canvas(32, 96)
    d.ellipse((4, 88, 28, 95), fill=(50, 52, 55))
    d.rectangle((14, 20, 17, 90), fill=(90, 92, 96))
    d.polygon([(4, 22), (28, 22), (22, 6), (10, 6)], fill=(240, 220, 150))
    d.ellipse((11, 18, 21, 26), fill=(255, 250, 200))
    return img


def plant():
    img, d = canvas(64, 80)
    for a in range(-70, 71, 20):
        r = math.radians(a - 90)
        x2, y2 = 32 + 30 * math.cos(r), 50 + 44 * math.sin(r)
        d.line((32, 52, x2, y2), fill=(40, 120, 50), width=5)
        d.ellipse((x2 - 6, y2 - 4, x2 + 6, y2 + 4), fill=(60, 160, 70))
    d.polygon([(18, 52), (46, 52), (42, 79), (22, 79)], fill=(170, 90, 50), outline=(110, 55, 30))
    return img


def poster():
    img, d = canvas(64, 80)
    for y in range(80):
        t = y / 79
        d.line((0, y, 63, y), fill=(int(30 + 200 * t), int(40 + 90 * t), int(110 - 40 * t)))
    d.ellipse((36, 16, 54, 34), fill=(255, 230, 120))
    d.polygon([(0, 62), (18, 36), (30, 50), (44, 30), (63, 58), (63, 79), (0, 79)], fill=(35, 30, 50))
    d.rectangle((0, 0, 63, 79), outline=(200, 190, 160), width=3)
    font = ImageFont.load_default()
    d.text((7, 4), "REBOOT", fill=(255, 255, 255), font=font)
    d.text((7, 66), "BEACON", fill=(255, 220, 120), font=font)
    return img


def grate():
    img, d = canvas(64, 64)
    for x in range(0, 64, 10):
        d.rectangle((x, 0, x + 3, 63), fill=(105, 110, 115))
        d.line((x + 1, 0, x + 1, 63), fill=(150, 155, 160))
    for y in (0, 30, 60):
        d.rectangle((0, y, 63, y + 3), fill=(80, 84, 88))
    return img


def blaster():
    img, d = canvas(160, 120)
    d.polygon([(60, 119), (100, 119), (96, 70), (64, 70)], fill=(120, 85, 65))
    d.polygon([(66, 72), (94, 72), (90, 20), (70, 20)], fill=(70, 78, 90), outline=(35, 40, 48))
    d.polygon([(72, 24), (88, 24), (86, 4), (74, 4)], fill=(50, 56, 66))
    d.rectangle((76, 36, 84, 64), fill=(40, 200, 230))
    d.rectangle((78, 38, 82, 62), fill=(180, 250, 255))
    d.ellipse((75, 0, 85, 8), fill=(40, 200, 230))
    d.polygon([(64, 70), (96, 70), (102, 82), (58, 82)], fill=(55, 62, 72))
    return img


def door(stripe):
    img, d = canvas(64, 128)
    d.rectangle((0, 0, 63, 127), fill=(95, 102, 110))
    for y in range(0, 128, 32):
        d.rectangle((3, y + 3, 60, y + 28), outline=(70, 76, 84), width=2)
    for x in (6, 57):
        for y in range(8, 128, 24):
            d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=(150, 156, 164))
    if stripe:
        d.rectangle((0, 56, 63, 67), fill=stripe)
    d.rectangle((48, 62, 55, 78), fill=(200, 175, 60), outline=(120, 100, 30))
    d.rectangle((50, 66, 60, 70), fill=(225, 200, 80))
    return img


def button(on):
    img, d = canvas(32, 32)
    d.rounded_rectangle((2, 2, 29, 29), 4, fill=(60, 64, 70), outline=(30, 32, 36), width=2)
    color = (60, 220, 90) if on else (210, 50, 40)
    d.ellipse((8, 8, 23, 23), fill=color, outline=(20, 20, 20))
    d.ellipse((11, 10, 16, 14), fill=tuple(min(255, c + 90) for c in color))
    return img


def acid():
    img, d = canvas(64, 64)
    d.rectangle((0, 0, 63, 63), fill=(70, 150, 40))
    for k in range(40):
        x = (k * 37) % 64
        y = (k * 23 + k * k) % 64
        r = 2 + k % 4
        d.ellipse((x - r, y - r, x + r, y + r), fill=(140, 220, 60) if k % 3 else (40, 110, 30))
    return img


def exit_sign():
    img, d = canvas(64, 32)
    d.rectangle((0, 0, 63, 31), fill=(20, 110, 50), outline=(220, 240, 220), width=2)
    font = ImageFont.load_default()
    d.text((19, 9), "EXIT", fill=(240, 255, 240), font=font)
    d.polygon([(48, 10), (58, 16), (48, 22)], fill=(240, 255, 240))
    return img


def orb(core, glow):
    img, d = canvas(32, 32)
    for r in range(15, 3, -1):
        a = int(255 * (1 - (r - 4) / 12) ** 1.5)
        c = tuple(int(glow[i] + (core[i] - glow[i]) * (1 - r / 15)) for i in range(3))
        d.ellipse((16 - r, 16 - r, 16 + r, 16 + r), fill=c + (255 if r < 13 else 0,))
    d.ellipse((12, 12, 20, 20), fill=(255, 255, 255))
    return img


def spark():
    img, d = canvas(32, 32)
    for k in range(10):
        a = k * math.pi / 5
        d.line((16, 16, 16 + 14 * math.cos(a), 16 + 14 * math.sin(a)), fill=(255, 220, 90), width=2)
    d.ellipse((11, 11, 21, 21), fill=(255, 250, 200))
    return img


def explosion(frame):
    img, d = canvas(64, 64)
    r = 10 + frame * 7
    colors = [(255, 250, 200), (255, 200, 60), (240, 110, 30), (120, 60, 40)]
    for k in range(12):
        a = k * math.pi / 6 + frame
        rr = r * (0.7 + 0.3 * ((k * 7) % 3) / 2)
        x, y = 32 + rr * 0.6 * math.cos(a), 32 + rr * 0.6 * math.sin(a)
        d.ellipse((x - rr / 2, y - rr / 2, x + rr / 2, y + rr / 2), fill=colors[min(3, frame + k % 2)])
    d.ellipse((32 - r / 2, 32 - r / 2, 32 + r / 2, 32 + r / 2), fill=colors[frame])
    return img


def robot_wreck():
    img, d = canvas(64, 40)
    d.polygon([(6, 39), (14, 24), (34, 20), (52, 26), (60, 39)], fill=(60, 72, 90))
    d.rectangle((20, 14, 36, 26), fill=(150, 154, 160))
    d.rectangle((36, 18, 38, 22), fill=(90, 20, 15))
    d.line((40, 28, 58, 22), fill=(30, 32, 36), width=4)
    for x, y in ((12, 32), (28, 30), (46, 33)):
        d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=(40, 40, 40))
    d.line((24, 12, 18, 2), fill=(200, 200, 200), width=1)
    return img


def blaster_fire():
    img = blaster()
    d = ImageDraw.Draw(img)
    for k in range(8):
        a = -math.pi / 2 + (k - 3.5) * 0.25
        d.line((80, 4, 80 + 26 * math.cos(a), 4 + 26 * math.sin(a)), fill=(150, 240, 255), width=3)
    d.ellipse((70, -6, 90, 14), fill=(220, 255, 255))
    return img


def title():
    img, d = canvas(320, 80)
    font = ImageFont.load_default(size=56) if hasattr(ImageFont, "truetype") else ImageFont.load_default()
    for off, col in ((4, (20, 40, 70)), (0, (120, 210, 255))):
        d.text((18 + off, 6 + off), "BEACON", fill=col, font=font)
    d.line((18, 72, 300, 72), fill=(255, 200, 80), width=3)
    return img


def main():
    if not os.path.isdir(OUT):
        sys.exit("texture/ not found")
    for k in range(8):
        write_xpm(render_robot(k), f"spr_robot{k}")
    write_xpm(medkit(), "item_medkit")
    write_xpm(ammo(), "item_ammo")
    write_xpm(key((220, 40, 40)), "item_key_red")
    write_xpm(key((50, 110, 230)), "item_key_blue")
    write_xpm(chip(), "item_chip")
    write_xpm(crate(), "obj_crate")
    write_xpm(barrel(), "obj_barrel")
    write_xpm(lamp(), "obj_lamp")
    write_xpm(plant(), "obj_plant")
    write_xpm(poster(), "decal_poster")
    write_xpm(grate(), "grate")
    write_xpm(blaster(), "hud_blaster")
    write_xpm(door(None), "door_metal")
    write_xpm(door((200, 40, 40)), "door_red")
    write_xpm(door((50, 100, 220)), "door_blue")
    write_xpm(button(False), "decal_button_off")
    write_xpm(button(True), "decal_button_on")
    write_xpm(acid(), "floor_acid")
    write_xpm(exit_sign(), "decal_exit")
    write_xpm(orb((220, 250, 255), (40, 150, 255)), "proj_plasma")
    write_xpm(orb((255, 230, 200), (255, 60, 30)), "proj_enemy")
    write_xpm(spark(), "fx_spark")
    for k in range(4):
        write_xpm(explosion(k), f"fx_explosion{k}")
    write_xpm(robot_wreck(), "spr_robot_dead")
    write_xpm(blaster_fire(), "hud_blaster_fire")
    write_xpm(title(), "hud_title")


if __name__ == "__main__":
    main()
