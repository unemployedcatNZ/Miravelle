"""The great window: the castle by the sea at sunrise. It lights up pane by pane while the game loads, then hangs
behind the login screen. Writes window.png (lit) and window-order.png (when each pane lights, dark first)."""

import math
import random
import sys
from concurrent.futures import ThreadPoolExecutor

from glass import jitter, mix, points, ramp, render

W, H = 1920, 1080
SUN = (1235, 452)
rng = random.Random(7)
panes = []  # (points, colour, lead, order)


def pane(pts, colour, lead=5.0, order=None, light=0.05):
    if order is None:
        cx, cy = sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)
        order = math.dist((cx, cy), SUN) / 1420
    panes.append((pts, jitter(colour, rng, light), lead, min(1, max(0, order + rng.uniform(-.05, .05)))))


# Sky: rings of panes round the sun, gold through rose to deep blue.
SKY = [(0, "#fff3c4"), (.07, "#ffd766"), (.16, "#ffab4a"), (.26, "#f4735a"), (.37, "#c94f83"), (.5, "#6e57b8"), (.66, "#2f6cc4"), (.82, "#1f4f9e"), (1, "#173a78")]
RINGS = [0, 86, 150, 226, 318, 428, 560, 716, 900, 1120, 1400, 1800]
COUNTS = [1, 14, 14, 28, 28, 28, 42, 42, 42, 56, 56]
for i, (r0, r1) in reversed(list(enumerate(zip(RINGS, RINGS[1:])))):  # from the outside in, each tucked under the next
    n = COUNTS[i]
    if n == 1:
        pane([(SUN[0] + r1 * math.cos(a / 24 * math.tau), SUN[1] + r1 * math.sin(a / 24 * math.tau)) for a in range(24)], "#fff6d0", 7, 0)
        continue
    turn = (i % 2) * math.pi / n
    at = lambda r, a: (SUN[0] + r * math.cos(a), SUN[1] + r * math.sin(a))
    for k in range(n):
        a0, a1 = k / n * math.tau + turn, (k + 1) / n * math.tau + turn
        edge = [at(r1 * (1 + (.045 * math.sin(t / 8 * math.pi) if i % 2 else 0)), a0 + (a1 - a0) * t / 8) for t in range(9)]
        pane(edge + [at(r0 * .97, a1), at(r0 * .97, a0)], ramp(SKY, (r0 + r1) / 2 / 1450), 5)

# Clouds: long low panes of milky glass.
for cx, cy, s, tone in [(560, 250, 1.25, "#d9d3ee"), (1640, 210, 1.05, "#e9cfe0"), (880, 130, .8, "#c8cdf0"), (230, 430, .9, "#a9b8e6")]:
    puffs = [(-150, 0, 52), (-88, -26, 62), (-8, -44, 76), (78, -24, 62), (146, 0, 50)]
    for dx, dy, r in puffs:
        x, y = cx + dx * s, cy + dy * s
        arc = [(x + r * s * math.cos(math.pi + a / 10 * math.pi), y + r * s * math.sin(math.pi + a / 10 * math.pi)) for a in range(11)]
        pane(arc + [(x + r * s, cy + 14 * s), (x - r * s, cy + 14 * s)], tone, 5, light=.04)
    under = [(cx + (-3 + 196 * math.cos(a / 16 * math.pi)) * s, cy + (14 + 20 * abs(math.sin(a / 16 * math.pi)) ** .7) * s) for a in range(17)]
    pane(under, mix(tone, "#7f86c9", .45), 5)

# The sea: rolling bands, with the sun's path down the middle of it.
SEA = [(0, "#2aa5b8"), (.35, "#1b7fae"), (.7, "#17609a"), (1, "#124679")]
level = lambda x, y, k: y + 9 * math.sin(x / (120 + k * 34) + k * 1.9) * (1 + k * .32)
rows = [690, 716, 748, 788, 838, 900, 976, 1100]
for k, (y0, y1) in enumerate(zip(rows, rows[1:])):
    x, step = -40 - rng.random() * 80, 84 + k * 30
    while x < W + 60:
        x1 = x + step * rng.uniform(.75, 1.3)
        mid = (x + x1) / 2
        colour = ramp(SEA, k / 6)
        glint = max(0, 1 - abs(mid - SUN[0]) / (110 + k * 40))
        if glint > .12:
            colour = jitter("#ffbe3a" if glint > .6 else "#ff7f4e" if glint > .36 else "#8a5bc4", rng, .05)
        xs = [x + (x1 - x) * t / 4 for t in range(5)]
        pane([(a, level(a, y0, k)) for a in xs] + [(a, level(a, y1, k + 1)) for a in reversed(xs)], colour, 5, light=.045)
        x = x1

# The island the castle stands on.
CLIFF = [(870, 742), (905, 690), (975, 655), (1060, 632), (1180, 620), (1330, 618), (1440, 634), (1530, 668), (1590, 700), (1632, 744)]
for (ax, ay), (bx, by) in zip(CLIFF, CLIFF[1:]):
    hx, hy = (ax + bx) / 2, (ay + by) / 2
    pane([(ax, ay), (bx, by), (bx, min(748, by + 42)), (ax, min(748, ay + 42))], "#4fae5b", 5)
    if max(ay, by) < 700:
        pane([(ax, ay + 42), (bx, by + 42), (hx + 6, 752), (ax - 4, 752)], "#8d7aa8", 5)
        pane([(bx, by + 42), (bx + 6, 752), (hx + 6, 752)], "#6a5b90", 5)


def wall(x0, x1, top, base, colour, courses=2, merlons=0):
    n = max(1, round((x1 - x0) / 46))
    for c in range(courses):
        y0, y1 = top + (base - top) * c / courses, top + (base - top) * (c + 1) / courses
        for i in range(n):
            a, b = x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n
            pane([(a, y0), (b, y0), (b, y1), (a, y1)], colour, 4, light=.035)
    for i in range(merlons):
        a = x0 + (x1 - x0) * (i + .18) / merlons
        b = x0 + (x1 - x0) * (i + .82) / merlons
        pane([(a, top - 15), (b, top - 15), (b, top), (a, top)], colour, 4)


def light(x, y, w, h):
    pane([(x - w / 2, y + h), (x - w / 2, y + h * .35), (x, y), (x + w / 2, y + h * .35), (x + w / 2, y + h)], "#ffe08a", 4, light=.02)


def tower(x, base, w, h, spire, stone, roof, windows=2, flag=None):
    top = base - h
    n = max(2, round(h / 62))
    for i in range(n):
        y0, y1 = top + h * i / n, top + h * (i + 1) / n
        pane([(x - w / 2, y0), (x + w * .12, y0), (x + w * .12, y1), (x - w / 2, y1)], stone, 4, light=.03)
        pane([(x + w * .12, y0), (x + w / 2, y0), (x + w / 2, y1), (x + w * .12, y1)], mix(stone, "#3b3570", .42), 4, light=.03)
    e = w * .15
    pane([(x - w / 2 - e, top - 12), (x + w / 2 + e, top - 12), (x + w / 2, top + 5), (x - w / 2, top + 5)], mix(stone, "#ffffff", .25), 4)
    tip = (x, top - 12 - spire)
    pane([(x - w / 2 - e, top - 12), (x - w * .05, top - 12), tip], roof, 4)
    pane([(x - w * .05, top - 12), (x + w / 2 + e, top - 12), tip], mix(roof, "#1b1440", .38), 4)
    for i in range(windows):
        light(x - w * .17, top + 22 + i * 62, w * .23, 31)
    if flag:
        pane([(x, tip[1] - 46), (x + 48, tip[1] - 36), (x, tip[1] - 23)], flag, 4)
        pane([(x - 1.5, tip[1] - 48), (x + 1.5, tip[1] - 48), (x + 1.5, tip[1]), (x - 1.5, tip[1])], "#ead9a0", 3)


STONE = "#b598c4"
tower(1075, 640, 52, 128, 78, "#a593c0", "#2f63b8", 1)
tower(1430, 640, 56, 142, 84, "#a593c0", "#2f63b8", 1)
tower(1168, 632, 66, 226, 112, STONE, "#c23a4e", 3, "#ffc94d")
tower(1326, 632, 60, 190, 102, STONE, "#c23a4e", 2)
tower(1246, 632, 88, 308, 148, "#c9b6d6", "#2456ad", 4, "#e2475a")
wall(1046, 1462, 566, 648, "#9c8cba", 2, 13)
tower(1046, 656, 62, 124, 66, STONE, "#c23a4e", 1)
tower(1466, 656, 62, 124, 66, STONE, "#c23a4e", 1)
pane([(1214, 650), (1214, 604), (1227, 582), (1246, 572), (1265, 582), (1278, 604), (1278, 650)], "#ffb648", 5)
pane([(1243, 650), (1243, 576), (1249, 576), (1249, 650)], "#8a4b22", 3)

# The near shore: hills, a winding path, and poppies.
HILL = [(-20, 905), (150, 868), (330, 860), (520, 888), (700, 936), (880, 992), (1030, 1050), (1120, 1100)]
for (ax, ay), (bx, by) in zip(HILL, HILL[1:]):
    n = 3
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        pane([(ax, ay + (1100 - ay) * t0), (bx, by + (1100 - by) * t0), (bx, by + (1100 - by) * t1), (ax, ay + (1100 - ay) * t1)],
             ramp([(0, "#7cc35a"), (.5, "#2f9157"), (1, "#17684e")], i / 2), 5, order=.72 + i * .08)
RIGHT = [(1290, 1100), (1420, 1034), (1560, 984), (1720, 938), (1840, 916), (1950, 908)]
for (ax, ay), (bx, by) in zip(RIGHT, RIGHT[1:]):
    for i in range(2):
        t0, t1 = i / 2, (i + 1) / 2
        pane([(ax, ay + (1100 - ay) * t0), (bx, by + (1100 - by) * t0), (bx, by + (1100 - by) * t1), (ax, ay + (1100 - ay) * t1)],
             ["#3aa05c", "#1a6f53"][i], 5, order=.8 + i * .08)
for x, y, r in [(180, 952, 24), (262, 1000, 29), (420, 968, 22), (560, 1020, 27), (1640, 1020, 25), (1760, 984, 22), (1850, 1036, 28), (90, 1030, 26)]:
    pane([(x - 2, y), (x + 3, y), (x + 9, y + 62), (x + 3, y + 62)], "#1c7a4a", 3, .9)
    for k in range(5):
        a, b = k / 5 * math.tau - .5, (k + 1) / 5 * math.tau - .5
        m = (a + b) / 2
        pane([(x, y), (x + r * .8 * math.cos(a), y + r * .8 * math.sin(a)), (x + r * 1.15 * math.cos(m), y + r * 1.15 * math.sin(m)),
              (x + r * .8 * math.cos(b), y + r * .8 * math.sin(b))], "#e5394f", 3.5, .9)
    pane([(x + r * .26 * math.cos(k / 8 * math.tau), y + r * .26 * math.sin(k / 8 * math.tau)) for k in range(8)], "#ffc94d", 3, .9)
# Gulls.
for x, y, s in [(760, 330, 1), (700, 392, .7), (1560, 400, .8), (850, 412, .55)]:
    pane([(x, y), (x - 34 * s, y - 20 * s), (x - 74 * s, y - 12 * s), (x - 36 * s, y - 4 * s), (x, y + 12 * s)], "#f6f4ff", 3.5)
    pane([(x, y), (x + 32 * s, y - 24 * s), (x + 76 * s, y - 22 * s), (x + 38 * s, y - 6 * s), (x, y + 12 * s)], "#dcd8f4", 3.5)


def svg():
    shapes = "".join(f'<polygon points="{points(p)}" fill="{c}" stroke="{c}" stroke-width="1"/>'
                     f'<polygon points="{points(p)}" fill="url(#sheen)" stroke="none"/>'
                     f'<polygon points="{points(p)}" fill="none" stroke="#05060a" stroke-opacity=".3" stroke-width="{w * 1.7:.1f}"/>'
                     f'<polygon points="{points(p)}" fill="none" stroke="#0b0d12" stroke-width="{w}" stroke-linejoin="round"/>'
                     f'<polygon points="{points(p)}" fill="none" stroke="#77808e" stroke-opacity=".5" stroke-width="{w * .2:.1f}" transform="translate(-.8,-.9)"/>'
                     for p, c, w, _ in panes)
    return f'''<svg width="{W}" height="{H}" viewBox="0 0 {W} {H}" xmlns="http://www.w3.org/2000/svg" style="filter:saturate(1.42) contrast(1.14) brightness(.9)"><defs>
<linearGradient id="sheen" x1="0" y1="0" x2=".8" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".16"/><stop offset=".45" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#050318" stop-opacity=".25"/></linearGradient>
<filter id="streak" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".006 .045" numOctaves="4" seed="4"/><feColorMatrix values="0 0 0 0 .5  0 0 0 0 .5  0 0 0 0 .5  1.1 0 0 0 -.3"/></filter>
<filter id="grain" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".011 .02" numOctaves="2" seed="9"/><feColorMatrix values="1.1 0 0 0 -.02  1.1 0 0 0 -.02  1.1 0 0 0 -.02  0 0 0 0 1"/></filter>
<filter id="bloom" x="-5%" y="-5%" width="110%" height="110%"><feGaussianBlur stdDeviation="26"/></filter>
<radialGradient id="sun" gradientUnits="userSpaceOnUse" cx="{SUN[0]}" cy="{SUN[1]}" r="1150"><stop offset="0" stop-color="#fff2c0" stop-opacity=".75"/><stop offset=".22" stop-color="#ffc071" stop-opacity=".3"/><stop offset=".6" stop-color="#ff9a6a" stop-opacity="0"/><stop offset="1" stop-color="#02030c" stop-opacity=".0"/></radialGradient>
</defs><rect width="{W}" height="{H}" fill="#0b0d12"/><g id="g">{shapes}</g>
<rect width="{W}" height="{H}" filter="url(#grain)" style="mix-blend-mode:soft-light" opacity=".7"/>
<rect width="{W}" height="{H}" filter="url(#streak)" style="mix-blend-mode:soft-light" opacity=".3"/>
<use href="#g" filter="url(#bloom)" style="mix-blend-mode:screen" opacity=".16"/>
<rect width="{W}" height="{H}" fill="url(#sun)" style="mix-blend-mode:soft-light"/></svg>'''


def order():
    grey = lambda o: "#%02x%02x%02x" % ((round(o * 255),) * 3)
    return f'<svg width="{W}" height="{H}" xmlns="http://www.w3.org/2000/svg" shape-rendering="crispEdges">' + "".join(
        f'<polygon points="{points(p)}" fill="{grey(o)}"/>' for p, c, w, o in panes) + "</svg>"


if __name__ == "__main__":
    out = sys.argv[1]
    with ThreadPoolExecutor() as pool:
        list(pool.map(lambda job: render(job[0], W, H, f"{out}/{job[1]}.png", False), [(svg(), "window"), (order(), "window-order")]))
    print(len(panes), "panes")
