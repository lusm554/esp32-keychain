"""Generate colored character frames for the Lily sketch, using Python's standard library."""

import argparse
import math
from collections import Counter
from itertools import groupby
from pathlib import Path

COLS, ROWS = 46, 38
FPS, FRAME_COUNT = 120, 864
SAMPLES = 4

# Background, greenery and pollen, then four shades per flower color.
PALETTE = (
    0x000000, 0x30374A, 0x226044, 0x3B9160, 0x68BD76, 0xB6E692,
    0xA36444, 0xFFD17D,
    0x553767, 0x8B5EA3, 0xBB92D3, 0xEBCDFF,  # Lavender
    0x6C1630, 0xBE2746, 0xF3485C, 0xFF9A88,  # Scarlet
    0x77532C, 0xD5A245, 0xF5CC65, 0xFFF2AA,  # Gold
    0x461C41, 0x872650, 0xB84573, 0xF478A1,  # Burgundy
    0x732358, 0xB3418F, 0xF36BC2, 0xFFC0E3,  # Pink
    0x956252, 0xDFA18B, 0xFFE0C6, 0xFFF5DC,  # Cream
    0x2F574F, 0x6F9688, 0x9CC9AC, 0xE0F5D1,  # Pale green
)

# Layers are drawn back to front. Coordinates are in character cells.
# Each entry has a center, reach, rotation, opening time and palette base.
FLOWERS = (
    ((23.0, 6.8), 6.0, -.26, 1.22, 8),
    ((12.1, 13.5), 6.1, -.42, 1.70, 32),
    ((35.9, 10.1), 6.5, .15, 1.51, 16),
    ((35.4, 17.4), 6.3, .50, 2.12, 20),
    ((10.8, 20.5), 5.3, -.65, 2.35, 16),
    ((23.9, 12.1), 8.3, -.03, 1.80, 12),
    ((16.0, 21.1), 8.0, -.30, 2.30, 24),
    ((27.8, 24.7), 8.65, .25, 2.67, 28),
)


def ease(start, end, time):
    t = min(1.0, max(0.0, (time - start) / (end - start)))
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * t


def curve(start, end, bend, t):
    dx, dy = end[0] - start[0], end[1] - start[1]
    length = max(math.hypot(dx, dy), 0.01)
    offset = math.sin(math.pi * t) * bend
    return (start[0] + dx * t - dy / length * offset,
            start[1] + dy * t + dx / length * offset)


class Scene:
    def __init__(self):
        self.width = COLS * SAMPLES
        self.height = ROWS * SAMPLES
        self.rows = [bytearray(self.width) for _ in range(self.height)]

    def polygon(self, points, color):
        if not points:
            return
        edges = list(zip(points, points[1:] + points[:1]))
        top = max(0, math.floor(min(y for _, y in points) * SAMPLES))
        bottom = min(self.height, math.ceil(max(y for _, y in points) * SAMPLES))
        for row in range(top, bottom):
            y = (row + 0.5) / SAMPLES
            crossings = sorted(
                x1 + (y - y1) / (y2 - y1) * (x2 - x1)
                for (x1, y1), (x2, y2) in edges
                if min(y1, y2) <= y < max(y1, y2)
            )
            for left, right in zip(crossings[::2], crossings[1::2]):
                first = max(0, math.ceil(left * SAMPLES - 0.5))
                last = min(self.width, math.ceil(right * SAMPLES - 0.5))
                if first < last:
                    self.rows[row][first:last] = bytes([color]) * (last - first)

    def ribbon(self, start, end, bend, width, color, taper, reveal=1.0):
        """Draw a curved, possibly tapered strip up to its current growth point."""
        if reveal <= 0 or start == end:
            return
        dx, dy = end[0] - start[0], end[1] - start[1]
        length = math.hypot(dx, dy)
        nx, ny = -dy / length, dx / length
        sides = ([], [])
        for i in range(17):
            t = i / 16 * reveal
            x, y = curve(start, end, bend, t)
            half = width * taper(t) / 2
            sides[0].append((x + nx * half, y + ny * half))
            sides[1].append((x - nx * half, y - ny * half))
        self.polygon(sides[0] + sides[1][::-1], color)

    def dot(self, x, y, radius, color):
        self.polygon([(x, y - radius), (x + radius, y),
                      (x, y + radius), (x - radius, y)], color)

    def cells(self, fade):
        for y in range(ROWS):
            scanlines = self.rows[y * SAMPLES:(y + 1) * SAMPLES]
            for x in range(COLS):
                # Fade by dropping the same cells in a stable spatial pattern.
                if (x * 53 + y * 97 + x * y * 17) % 101 < fade * 101:
                    yield 0
                    continue
                counts = Counter(
                    pixel for scanline in scanlines
                    for pixel in scanline[x * SAMPLES:(x + 1) * SAMPLES]
                    if pixel
                )
                filled = sum(counts.values())
                if filled < 3:
                    yield 0
                    continue
                color = max(counts, key=lambda value: (counts[value], value))
                if counts[7] >= 3:
                    color = 7
                glyph = 1 + filled * 7 // (SAMPLES * SAMPLES)
                if filled >= 8:
                    glyph += (x * 7 + y * 11) % 3 - 1
                yield glyph << 6 | color


def tapered(t):
    return math.sin(math.pi * t) ** 0.85


def petal_width(t):
    return (.30 * (1 - t) + math.sin(math.pi * t) ** .86) * (1 - .06 * t)


def stem_width(t):
    return 1 - t * .6


def draw_leaf(scene, start, tip, bend, width, growth):
    scene.ribbon(start, tip, bend, width, 2, tapered, growth)
    scene.ribbon(start, tip, bend + .25, width * .58, 3, tapered, growth)
    scene.ribbon(start, tip, bend + .35, .46, 4, tapered, growth)


def offset(center, angle, reach, tilt=1.0):
    return (center[0] + math.cos(angle) * reach,
            center[1] + math.sin(angle) * reach * tilt)


def draw_flower(scene, center, reach, rotation, time, base):
    bud = ease(-.43, .06, time) * (1 - ease(.02, .55, time))
    if bud > 0:
        tip = offset(center, -math.pi / 2 + rotation, reach * .60 * bud)
        scene.ribbon(center, tip, .40, reach * .37 * bud, base + 1, tapered)
        scene.ribbon(center, tip, .55, reach * .16 * bud, base + 3, tapered)

    for index in (0, 1, 5, 2, 4, 3):
        lag = (index % 3) * .082
        opening = ease(lag, 1.38 + lag, time)
        if opening <= 0:
            continue
        angle = -math.pi / 2 + rotation + index * math.tau / 6
        length = reach * (1, 1.02, .94, .94, 1.0, .90)[index]
        curl = math.sin(time * 2.7 + index * 1.21) * .32 * opening
        tip = offset(center, angle, length * lerp(.35, 1, opening) + curl, .77)
        tip = (tip[0], tip[1] - reach * .50 * (1 - opening))
        width = reach * lerp(.17, .49, opening)
        bend = (.19 if index in (1, 2, 4) else -.19) * length * opening + curl
        front = index in (2, 3, 4)
        scene.ribbon(center, tip, bend, width, base, petal_width)
        scene.ribbon(center, tip, bend + .34, width * .82, base + 1, tapered)
        scene.ribbon(center, tip, bend + .60, width * .55, base + 2, tapered, .93)
        scene.ribbon(center, tip, bend + .72, width * (.27 if front else .16),
                     base + 3, tapered, .82)

    extent = ease(.49, 1.50, time)
    if extent > 0:
        throat = reach * (.07 + .10 * extent)
        scene.ribbon((center[0] - throat, center[1] + .1),
                     (center[0] + throat, center[1] + .2),
                     0, throat * 1.65, base + 1, tapered)
        scene.ribbon((center[0] - throat * .58, center[1] + .17),
                     (center[0] + throat * .58, center[1] + .24),
                     0, throat, base + 2, tapered)
        for i in range(5):
            angle = -2.96 + rotation + i * .63
            flutter = .09 * math.sin(time * 3.2 + i)
            tip = offset(center, angle + flutter, reach * extent * (.35 + .04 * (i % 3)), .96)
            scene.ribbon(center, tip, .13 * i * extent, .48, base + 3, stem_width)
            scene.ribbon(tip, (tip[0] + .66, tip[1] - .15), 0, .70, 7, tapered)
        scene.ribbon((center[0] - .62, center[1]), (center[0] + .76, center[1] + .3),
                     0, 1.1, 6, tapered)


def draw_air(scene, time):
    for x, y in ((4.5, 5.5), (10.4, 2.5), (37.5, 3.3), (42.5, 13.5), (4.5, 16.8),
                 (3.4, 25.5), (41.5, 24.5), (9.5, 32.8), (35.5, 34.5), (38.3, 29.5)):
        radius = .32 + .19 * math.sin(time * 2.4 + x)
        scene.dot(x, y, radius, 1)

    for i in range(13):
        age = time - 3.35 - i * .15
        if not 0 < age < 1.85:
            continue
        side = -1 if i % 2 else 1
        x = 23 + side * (11.4 + (i % 4) * .82 + age * 4.2)
        y = 16.5 + (i % 6) * 2.0 - age * 7.7 + .75 * math.sin(age * 5 + i)
        light = math.sin(math.pi * age / 1.85)
        scene.dot(x, y, .83 * light, 7 if i % 3 == 0 else 17)


def draw_falling_petals(scene, time):
    for start, center, turn, color in (
        (4.47, (13.8, 18.1), -1.0, 25),
        (4.90, (33.9, 21.8), 1.0, 30),
        (5.20, (20.1, 9.0), -1.0, 13),
        (5.44, (36.0, 13.0), 1.0, 18),
        (5.77, (11.4, 22.0), -1.0, 10),
    ):
        age = time - start
        if age <= 0:
            continue
        x = center[0] + turn * (age * 5.9 + math.sin(age * 3.1) * 1.4)
        y = center[1] + age * (2.6 + age * 2.4)
        spin = age * 4.7 * turn
        first = offset((x, y), spin, -.93)
        last = offset((x, y), spin, 1.10)
        width = .30 + abs(math.cos(age * 4.8)) * .80
        scene.ribbon(first, last, .22, width, color, tapered)
        scene.ribbon(first, last, .23, width * .46, color + 1, tapered)


def draw_frame(time):
    scene = Scene()
    draw_air(scene, time)

    centers = []
    for index, (center, reach, rotation, opens, base) in enumerate(FLOWERS):
        wind = math.sin(time * 2.25 + index * .69)
        center = (center[0] + wind * .88, center[1] + wind * .35)
        centers.append(center)
        root = (21.5 + index * .54, 36.1 - index * .17)
        bend = (-2.0 if index % 2 else 1.9)
        growth = ease(index * .057, opens - .35, time)
        scene.ribbon(root, center, bend, 1.15, 3, stem_width, growth)
        scene.ribbon(root, center, bend + .31, .48, 5, stem_width, growth)

    for index, (start, tip, bend, width) in enumerate((
        ((22, 34), (7.5, 28.5), -2.4, 2.9), ((23, 35), (37.6, 31.7), -2.1, 2.5),
        ((20, 32), (11.8, 27.1), -.9, 2.45), ((24, 33), (40.4, 26.2), -1.9, 2.4),
        ((22, 30), (13.8, 24.2), -1.7, 2.4), ((24, 31), (33.4, 27.0), -1.2, 2.3),
        ((23, 35), (12.8, 34.6), 1.5, 2.1), ((24, 35), (31.7, 35.1), -1.1, 2.2),
        ((23, 28), (7.2, 18.0), -1.1, 2.3), ((26, 29), (42.8, 19.3), -1.2, 2.1),
    )):
        lag = (index % 4) * .13
        wind = math.sin(time * 2.35 + index)
        tip = (tip[0] + .83 * wind, tip[1] + .32 * wind)
        draw_leaf(scene, start, tip, bend, width * .74, ease(.45 + lag, 1.8 + lag, time))

    for center, (_, reach, rotation, opens, base) in zip(centers, FLOWERS):
        sway = .07 * math.sin(time * 2.4 + opens)
        draw_flower(scene, center, reach, rotation + sway, time - opens, base)
    draw_falling_petals(scene, time)
    return scene


def rgb565(rgb):
    return ((rgb >> 19) << 11) | (((rgb >> 10) & 63) << 5) | ((rgb >> 3) & 31)


def encode(cells, previous):
    """Emit either a skip over unchanged cells or a run of identical new cells."""
    delta = (cell if previous is None or cell != previous[i] else None
             for i, cell in enumerate(cells))
    for cell, group in groupby(delta):
        length = sum(1 for _ in group)
        if cell is None:
            yield 0x8000 | length
            continue
        while length > 0:
            run = min(length, 32)
            yield ((run - 1) << 10) | cell
            length -= run


def generate(output):
    key_interval = FPS // 2
    frames = []
    previous = None
    for i in range(FRAME_COUNT):
        time = i / FPS
        fade = ease(6.65, (FRAME_COUNT - 1) / FPS, time)
        cells = list(draw_frame(time).cells(fade))
        frames.append(list(encode(cells, None if i % key_interval == 0 else previous)))
        previous = cells
    offsets = [0]
    for frame in frames:
        offsets.append(offsets[-1] + len(frame))
    with output.open("w", encoding="ascii", newline="\n") as file:
        file.write("// Generated by tools/generate_lily.py.\n#pragma once\n#include <cstdint>\n\n")
        file.write("namespace lily_frames {\n")
        for name, value in (("columns", COLS), ("rows", ROWS), ("fps", FPS),
                            ("count", FRAME_COUNT), ("keyInterval", key_interval)):
            file.write(f"constexpr int {name} = {value};\n")
        colors = ", ".join(f"0x{rgb565(rgb):04X}" for rgb in PALETTE)
        file.write(f"constexpr uint16_t palette[] = {{{colors}}};\n")
        file.write("constexpr uint32_t offsets[] = {\n")
        for i in range(0, len(offsets), 12):
            file.write("    " + ", ".join(map(str, offsets[i:i + 12])) + ",\n")
        file.write("};\n// High bit: skip unchanged cells. Otherwise: length - 1, glyph, color.\n")
        file.write("constexpr uint16_t runs[] = {\n")
        for frame in frames:
            for i in range(0, len(frame), 12):
                file.write("    " + ", ".join(f"0x{run:04X}" for run in frame[i:i + 12]) + ",\n")
        file.write("};\n}  // namespace lily_frames\n")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", nargs="?", type=Path,
                        default=Path(__file__).resolve().parents[1] /
                        "firmware" / "Lily" / "LilyFrames.h")
    generate(parser.parse_args().output)
