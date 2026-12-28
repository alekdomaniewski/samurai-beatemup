#!/usr/bin/env python3
"""Draw the placeholder art of the game: a training-dummy swordsman and a rock.

Run from the repository root:  python3 tools/make_placeholders.py
Needs Pillow. The output goes to images/placeholder/ and is the same on every run.

Everything is drawn at half size and then scaled up 2x (nearest neighbour)
to get a pixel-art look. All coordinates below are half-size coordinates.
"""
import math
import struct
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT_DIR = Path(__file__).resolve().parent.parent / "images" / "placeholder"

SCALE = 2
SIZE = 64            # half-size frame: 64x64 becomes 128x128
WIDE = 192           # half-size Attack_3 frame: 192x64 becomes 384x128
FLOOR = 62           # lowest row of the boots (the outline adds row 63)

# The game uses the colour of pixel (0,0) as the transparent colour and ignores
# alpha while comparing, so no visible pixel may have this RGB value.
CLEAR = (255, 0, 255, 0)

OUTLINE = (28, 34, 40, 255)
TUNIC = (32, 150, 140, 255)
TUNIC_DARK = (22, 104, 100, 255)
TRIM = (150, 226, 204, 255)
ROPE = (214, 176, 96, 255)
PANTS = (122, 88, 62, 255)
PANTS_DARK = (88, 62, 46, 255)
BOOT = (62, 46, 40, 255)
BURLAP = (206, 172, 124, 255)
BURLAP_DARK = (164, 130, 90, 255)
STRAW = (232, 196, 82, 255)
STRAW_DARK = (176, 136, 52, 255)
BLADE = (188, 196, 206, 255)
BLADE_LIGHT = (240, 244, 248, 255)
HILT = (112, 70, 44, 255)


# ---------------------------------------------------------------- helpers

def polar(start, degrees, length):
    """Point at a given angle and distance. 0 = forward (right), 90 = up."""
    rad = math.radians(degrees)
    return (start[0] + math.cos(rad) * length, start[1] - math.sin(rad) * length)


def rounded(*points):
    return [(round(x), round(y)) for x, y in points]


def line(draw, a, b, colour, width):
    """Thick line with square ends."""
    draw.line(rounded(a, b), fill=colour, width=width)
    r = width // 2
    for x, y in rounded(a, b):
        draw.rectangle([x - r, y - r, x - r + width - 1, y - r + width - 1], fill=colour)


def joint(a, b, bend):
    """Knee or elbow: the middle of a-b, pushed sideways by 'bend' pixels."""
    mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = math.hypot(dx, dy) or 1
    return (mx + dy / n * bend, my - dx / n * bend)


def add_outline(img):
    """Put a 1 px dark border around everything that is drawn."""
    alpha = img.getchannel("A")
    grown = alpha.filter(ImageFilter.MaxFilter(3))
    edge = ImageChops.subtract(grown, alpha)
    img.paste(OUTLINE, (0, 0), edge)


# ---------------------------------------------------------------- character

def draw_leg(d, hip, foot, bend, colour):
    knee = joint(hip, foot, bend)
    line(d, hip, knee, colour, 4)
    line(d, knee, foot, colour, 3)
    x, y = round(foot[0]), round(foot[1])
    d.rectangle([x - 2, y - 2, x + 3, y], fill=BOOT)


def draw_arm(d, shoulder, hand, colour):
    elbow = joint(shoulder, hand, -3)
    line(d, shoulder, elbow, colour, 3)
    line(d, elbow, hand, colour, 3)
    x, y = round(hand[0]), round(hand[1])
    d.rectangle([x - 1, y - 1, x + 1, y + 1], fill=BURLAP)


def draw_sword(d, hand, angle, length=15):
    guard = polar(hand, angle, 3)
    tip = polar(hand, angle, length + 3)
    d.line(rounded(polar(hand, angle, -3), guard), fill=HILT, width=2)
    d.line(rounded(polar(guard, angle + 90, 3), polar(guard, angle - 90, 3)), fill=ROPE, width=1)
    d.line(rounded(guard, tip), fill=BLADE, width=2)
    d.line(rounded(polar(guard, angle, 2), tip), fill=BLADE_LIGHT, width=1)


def draw_head(d, centre):
    """Faceless burlap head with a stitched seam."""
    x, y = round(centre[0]), round(centre[1])
    d.ellipse([x - 5, y - 5, x + 5, y + 5], fill=BURLAP)
    d.rectangle([x - 4, y + 2, x + 3, y + 3], fill=BURLAP_DARK)
    for sy in (y - 1, y + 1, y + 3):
        d.point((x + 2, sy), fill=HILT)


def draw_hat(d, base, tilt=0):
    """Wide conical straw hat. 'base' is the middle of the brim."""
    def turn(px, py):
        rad = math.radians(tilt)
        return (base[0] + px * math.cos(rad) - py * math.sin(rad),
                base[1] + px * math.sin(rad) + py * math.cos(rad))

    d.polygon(rounded(turn(-10, 0), turn(0, -7), turn(10, 0), turn(8, 2), turn(-8, 2)), fill=STRAW)
    d.line(rounded(turn(-9, 1), turn(9, 1)), fill=STRAW_DARK, width=1)
    d.line(rounded(turn(0, -6), turn(4, -1)), fill=STRAW_DARK, width=1)
    d.line(rounded(turn(-1, -5), turn(-5, -1)), fill=STRAW_DARK, width=1)


def fighter(size=(SIZE, SIZE), cx=32, hip=(0, 48), lean=4,
            front_foot=(6, FLOOR), back_foot=(-6, FLOOR), bend=(3, 3),
            front_hand=(10, 45), back_hand=(-7, 49), sword=35,
            head_drop=0, hat=True):
    """One frame of the swordsman, facing right.

    x values are relative to the body centre 'cx', y values are frame rows.
    """
    img = Image.new("RGBA", size, CLEAR)
    d = ImageDraw.Draw(img)

    pelvis = (cx + hip[0], hip[1])
    chest = polar(pelvis, 90 - lean, 11)
    head = polar(chest, 90 - lean, 6)
    head = (head[0], head[1] + head_drop)
    ffoot = (cx + front_foot[0], front_foot[1])
    bfoot = (cx + back_foot[0], back_foot[1])
    fhand = (cx + front_hand[0], front_hand[1])
    bhand = (cx + back_hand[0], back_hand[1])

    # back to front
    draw_arm(d, (chest[0] - 2, chest[1] + 1), bhand, TUNIC_DARK)
    draw_leg(d, (pelvis[0] - 2, pelvis[1]), bfoot, bend[1], PANTS_DARK)
    draw_leg(d, (pelvis[0] + 1, pelvis[1]), ffoot, bend[0], PANTS)

    line(d, pelvis, chest, TUNIC, 8)
    d.line(rounded((chest[0] + 2, chest[1] - 1), (pelvis[0] - 1, pelvis[1] - 3)), fill=TRIM, width=1)
    d.line(rounded((pelvis[0] - 4, pelvis[1] - 1), (pelvis[0] + 3, pelvis[1] - 1)), fill=ROPE, width=2)

    draw_head(d, head)
    if hat:
        draw_hat(d, (head[0], head[1] - 4), lean * 0.4)

    if sword is not None:
        draw_sword(d, fhand, sword)
    draw_arm(d, (chest[0] + 2, chest[1] + 1), fhand, TUNIC)

    add_outline(img)
    return img


def arc(img, centre, rx, ry, start, end, thick, colours):
    """Crescent of energy: thickest in the middle, pointed at both ends.

    Angles are clockwise from 'forward'. 'colours' go from outside to inside.
    """
    d = ImageDraw.Draw(img)
    steps = 24
    for i, colour in enumerate(colours):
        width = thick * (len(colours) - i) / len(colours)
        outer, inner = [], []
        for s in range(steps + 1):
            t = s / steps
            a = math.radians(start + (end - start) * t)
            w = width * math.sin(math.pi * t)
            outer.append((centre[0] + rx * math.cos(a), centre[1] + ry * math.sin(a)))
            inner.append((centre[0] + (rx - w) * math.cos(a), centre[1] + (ry - w) * math.sin(a)))
        d.polygon(rounded(*(outer + inner[::-1])), fill=colour)
    return img


# ---------------------------------------------------------------- animations

def idle():
    frames = []
    for bob in (0, 0, 1, 1, 1, 0):
        frames.append(fighter(hip=(0, 48 + bob), front_hand=(9, 44 + bob),
                              back_hand=(-7, 48 + bob), sword=40 - bob * 3))
    return frames


def run():
    frames = []
    for i in range(8):
        a = 2 * math.pi * i / 8

        def foot(phase):
            lift = max(0.0, math.cos(a + phase)) * 7      # in the air while moving forward
            return (math.sin(a + phase) * 11, FLOOR - lift)

        swing = math.sin(a)
        bob = round(abs(math.cos(a)) * 2) - 1
        frames.append(fighter(hip=(0, 47 + bob), lean=18, front_foot=foot(0),
                              back_foot=foot(math.pi), bend=(5, 5),
                              front_hand=(8 - swing * 4, 45 + bob),
                              back_hand=(-3 + swing * 9, 45 + bob), sword=200 + swing * 8))
    return frames


def jump():
    # The game moves the sprite up by itself, so only the pose changes here.
    # hip y, lean, front foot, back foot, front hand, back hand, sword angle
    poses = [
        (52, 14, (6, 62), (-6, 62), (9, 49), (-8, 50), 20),     # crouch
        (47, 12, (4, 58), (-5, 62), (11, 40), (-8, 42), 50),    # take off
        (47, 10, (8, 54), (-5, 60), (12, 36), (-10, 38), 65),   # rising
        (47, 6, (10, 54), (-7, 57), (12, 35), (-11, 37), 75),
        (48, 2, (9, 55), (-8, 56), (13, 37), (-12, 38), 60),    # top
        (48, 0, (8, 56), (-8, 56), (13, 40), (-12, 38), 40),
        (47, -2, (8, 57), (-6, 58), (12, 40), (-12, 36), 25),   # falling
        (47, -4, (7, 59), (-5, 60), (12, 38), (-11, 34), 20),
        (47, 0, (7, 61), (-5, 61), (12, 39), (-11, 37), 15),
        (50, 10, (7, 62), (-6, 62), (10, 45), (-10, 44), 10),   # landing
        (53, 20, (8, 62), (-7, 62), (10, 50), (-10, 49), 0),
        (50, 10, (6, 62), (-6, 62), (10, 46), (-8, 48), 25),
    ]
    return [fighter(hip=(0, h), lean=l, front_foot=ff, back_foot=bf, bend=(5, 5),
                    front_hand=fh, back_hand=bh, sword=s)
            for h, l, ff, bf, fh, bh, s in poses]


def strike(lean, hand, sword, hip=0, **extra):
    """Wide fighting stance used by all attacks."""
    args = dict(hip=(hip, 50), lean=lean, front_foot=(10, FLOOR), back_foot=(-10, FLOOR),
                bend=(4, 3), front_hand=hand, back_hand=(-9, 46), sword=sword)
    args.update(extra)
    return fighter(**args)


WHITE_ARC = [(206, 214, 226, 200), (250, 250, 255, 255)]
CYAN_ARC = [(40, 120, 230, 210), (80, 220, 255, 240), (235, 255, 255, 255)]
FIRE_ARC = [(176, 32, 60, 220), (244, 112, 32, 245), (255, 226, 96, 255)]


def attack_1():
    """Overhead cut: raise the sword, then swing it down in front."""
    frames = [
        strike(2, (6, 40), 80),
        strike(-4, (1, 34), 115),
        strike(0, (4, 33), 95),
        strike(12, (12, 39), 40),
        strike(18, (13, 47), -10),
        strike(14, (11, 50), -30),
    ]
    arc(frames[3], (38, 44), 24, 20, -85, 5, 6, WHITE_ARC)
    arc(frames[4], (38, 44), 25, 20, -55, 35, 6, WHITE_ARC)
    return frames


def attack_2():
    """Heavy thrust: pull back, then lunge."""
    frames = [
        strike(-6, (-3, 44), 5, hip=-2),
        strike(-10, (-7, 43), 0, hip=-3),
        strike(24, (13, 43), 0, hip=4, front_foot=(14, FLOOR)),
        strike(20, (12, 44), -5, hip=3, front_foot=(13, FLOOR)),
    ]
    d = ImageDraw.Draw(frames[2])
    for y, x0, x1 in ((38, 46, 60), (48, 50, 63), (52, 44, 54)):
        d.line([(x0, y), (x1, y)], fill=(250, 250, 255, 255), width=1)
    return frames


def attack_3():
    """Special: a blue wave that flies far forward. Frames are three times wider."""
    wide = dict(size=(WIDE, SIZE), cx=96)
    frames = [
        strike(-4, (-4, 40), 150, **wide),
        strike(20, (13, 44), 0, **wide),
        strike(24, (13, 46), -15, **wide),
    ]
    arc(frames[0], (90, 40), 20, 18, 100, 260, 4, CYAN_ARC)      # charging behind
    arc(frames[1], (108, 42), 27, 20, -80, 80, 11, CYAN_ARC)     # released
    arc(frames[2], (122, 42), 34, 21, -80, 80, 15, CYAN_ARC)     # far wave
    d = ImageDraw.Draw(frames[2])
    for y, x0, x1 in ((30, 118, 136), (42, 112, 138), (53, 120, 134)):
        d.line([(x0, y), (x1, y)], fill=CYAN_ARC[1], width=1)
    return frames


def attack_4():
    """Special: rising fire slash."""
    frames = [
        strike(20, (8, 52), -35, hip=-1),
        strike(10, (13, 47), -5),
        strike(-2, (10, 37), 55),
        strike(-6, (5, 33), 100),
    ]
    arc(frames[0], (31, 50), 24, 11, 40, 150, 5, FIRE_ARC)
    arc(frames[1], (36, 46), 25, 17, -20, 85, 9, FIRE_ARC)
    arc(frames[2], (36, 40), 26, 24, -60, 55, 11, FIRE_ARC)
    arc(frames[3], (34, 34), 27, 24, -95, 5, 7, FIRE_ARC)
    return frames


def shield():
    """Guard: sword held upright in front of the body."""
    frames = []
    for push in (0, 1):
        frame = strike(-4, (11 - push, 48), 88, front_foot=(8, FLOOR),
                       back_foot=(-9, FLOOR), back_hand=(10 - push, 43))
        arc(frame, (36, 43), 18 + push, 21 + push, -60, 60, 3,
            [(150, 226, 204, 220), (235, 255, 248, 255)])
        frames.append(frame)
    return frames


def hurt():
    """Recoil: the body is pushed backwards."""
    return [
        fighter(hip=(-2, 49), lean=-18, front_foot=(6, FLOOR), back_foot=(-10, FLOOR),
                front_hand=(8, 38), back_hand=(-15, 39), sword=20),
        fighter(hip=(-4, 51), lean=-28, front_foot=(5, FLOOR - 3), back_foot=(-11, FLOOR),
                front_hand=(6, 40), back_hand=(-18, 44), sword=-5, head_drop=1),
    ]


def dead():
    """Stagger, drop to the knees, lie on the back."""
    stagger = fighter(hip=(-2, 50), lean=-22, front_foot=(7, FLOOR), back_foot=(-9, FLOOR),
                      front_hand=(10, 46), back_hand=(-16, 42), sword=-20, head_drop=1)
    falling = fighter(hip=(2, 56), lean=-48, front_foot=(13, FLOOR), back_foot=(6, FLOOR),
                      bend=(6, 6), front_hand=(7, 56), back_hand=(-17, 55), sword=-8, head_drop=2)

    lying = Image.new("RGBA", (SIZE, SIZE), CLEAR)
    d = ImageDraw.Draw(lying)
    line(d, (30, 58), (44, 59), PANTS_DARK, 3)        # legs
    line(d, (30, 60), (45, 60), PANTS, 3)
    d.rectangle([45, 55, 47, 61], fill=BOOT)
    line(d, (19, 58), (29, 58), TUNIC, 7)             # body
    d.line([(28, 55), (28, 61)], fill=ROPE, width=2)
    d.line([(20, 57), (26, 61)], fill=TRIM, width=1)
    draw_head(d, (11, 57))
    line(d, (21, 57), (27, 61), TUNIC_DARK, 3)        # arm
    d.rectangle([28, 60, 30, 62], fill=BURLAP)
    draw_sword(d, (38, 52), 6, 14)                    # sword dropped behind the legs
    draw_hat(d, (52, 60), 12)                         # hat rolled away
    add_outline(lying)
    return [stagger, falling, lying]


# ---------------------------------------------------------------- rock

def rock():
    img = Image.new("RGBA", (86, 66), CLEAR)
    d = ImageDraw.Draw(img)
    d.polygon([(2, 65), (6, 40), (18, 18), (38, 4), (58, 8), (74, 26), (83, 48), (84, 65)],
              fill=(128, 130, 136, 255))
    d.polygon([(18, 18), (38, 4), (58, 8), (46, 24), (26, 30)], fill=(174, 176, 182, 255))
    d.polygon([(58, 8), (74, 26), (83, 48), (84, 65), (56, 65), (62, 40), (46, 24)],
              fill=(92, 94, 104, 255))
    d.polygon([(6, 40), (18, 18), (26, 30), (20, 52), (2, 65)], fill=(146, 148, 154, 255))
    d.line([(26, 30), (38, 40), (34, 52)], fill=(72, 74, 84, 255), width=1)
    d.line([(46, 24), (62, 40)], fill=(72, 74, 84, 255), width=1)
    for x, y, w in ((8, 61, 14), (30, 63, 22), (66, 60, 12)):   # moss at the bottom
        d.rectangle([x, y, x + w, 65], fill=(92, 134, 70, 255))
    add_outline(img)
    return img


# ---------------------------------------------------------------- saving

def write_bmp(path, img):
    """Save as a 32-bit top-down BMP with an alpha channel (BITMAPV5HEADER)."""
    w, h = img.size
    pixels = img.tobytes("raw", "BGRA")
    offset = 14 + 124
    file_header = struct.pack("<2sIHHI", b"BM", offset + len(pixels), 0, 0, offset)
    info = struct.pack("<IiiHHIIiiII", 124, w, -h, 1, 32, 3, len(pixels), 2835, 2835, 0, 0)
    masks = struct.pack("<IIII", 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    colour_space = struct.pack("<I", 0x73524742) + bytes(48)      # "sRGB"
    intent = struct.pack("<IIII", 4, 0, 0, 0)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(file_header + info + masks + colour_space + intent + pixels)


def upscale(img):
    return img.resize((img.width * SCALE, img.height * SCALE), Image.NEAREST)


def strip(frames):
    """Put the frames side by side in one picture."""
    w, h = frames[0].size
    sheet = Image.new("RGBA", (w * len(frames), h), CLEAR)
    for i, frame in enumerate(frames):
        sheet.paste(frame, (i * w, 0))
    return upscale(sheet)


def main():
    animations = {
        "Idle": idle, "Run": run, "Jump": jump,
        "Attack_1": attack_1, "Attack_2": attack_2, "Attack_3": attack_3, "Attack_4": attack_4,
        "Shield": shield, "Hurt": hurt, "Dead": dead,
    }
    for name, make in animations.items():
        write_bmp(OUT_DIR / "samurai" / f"{name}.bmp", strip(make()))
    write_bmp(OUT_DIR / "rock.bmp", upscale(rock()))
    print(f"Placeholder art written to {OUT_DIR}")


if __name__ == "__main__":
    main()
