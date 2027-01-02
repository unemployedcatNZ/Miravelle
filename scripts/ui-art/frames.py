"""The leaded pieces windows are built from, in clear glass (the game tints them): glass.png. And quarry.png, the faint
diamond leading behind every panel, which repeats in both directions."""

import math
import random
import sys

from glass import points, render

LEAD, EDGE = "#0c0e13", "#8d97a5"
rng = random.Random(4)
shapes = []


def pane(pts, light, lead=6.0):
    """A pane of clear glass: `light` 0 to 1 is how bright it is before the game colours it."""
    v = round(255 * min(1, max(0, light + rng.uniform(-.05, .05))))
    p = points(pts)
    shapes.append(f'<polygon points="{p}" fill="rgb({v},{v},{v})"/><polygon points="{p}" fill="url(#sheen)"/>'
                  f'<polygon points="{p}" fill="none" stroke="{LEAD}" stroke-width="{lead}" stroke-linejoin="round"/>')


def lead(pts, width, closed=True):
    tag = "polygon" if closed else "polyline"
    shapes.append(f'<{tag} points="{points(pts)}" fill="none" stroke="{LEAD}" stroke-width="{width}" stroke-linejoin="round"/>'
                  f'<{tag} points="{points(pts)}" fill="none" stroke="{EDGE}" stroke-width="{width * .22:.1f}" stroke-linejoin="round"/>')


def arc(x, y, r, a0, a1, n=10):
    return [(x + r * math.cos(a0 + (a1 - a0) * i / n), y + r * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]


def wedge(x, y, r0, r1, a0, a1, light, width=6.0):
    pane(arc(x, y, r1, a0, a1) + arc(x, y, r0, a1, a0), light, width)


def disc(x, y, r, fill):
    shapes.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{fill}"/>')


def circle(x, y, r, width):
    shapes.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="none" stroke="{LEAD}" stroke-width="{width}"/>'
                  f'<circle cx="{x}" cy="{y}" r="{r}" fill="none" stroke="{EDGE}" stroke-width="{width * .22:.1f}"/>')


# The crown (0, 0, 512 x 352): a fan window, its foot at 246, with a dark roundel for the picture hanging just below that.
X, Y, R = 256, 246, 236
for i in range(9):
    a0, a1 = math.pi + math.pi * i / 9, math.pi + math.pi * (i + 1) / 9
    wedge(X, Y, 120, 196, a0, a1, .78 if i % 2 else .96)
for i in range(18):
    a0, a1 = math.pi + math.pi * i / 18, math.pi + math.pi * (i + 1) / 18
    wedge(X, Y, 196, 228, a0, a1, .62 if i % 2 else .44)
shapes.append(f'<path d="M{X - 122} {Y}A122 122 0 0 1 {X + 122} {Y}Z" fill="#12151c"/>')
lead(arc(X, Y, 230, math.pi, math.tau, 48), 13, False)
lead(arc(X, Y, 196, math.pi, math.tau, 48), 8, False)
disc(X, Y - 30, 104, "#12151c")
circle(X, Y - 30, 104, 12)

# The rose (512, 0, 256 x 256): twelve petals round a dark roundel.
X = Y = 0
shapes.append('<g transform="translate(640 128)">')
for i in range(12):
    a0, a1 = math.tau * i / 12, math.tau * (i + 1) / 12
    wedge(0, 0, 78, 116, a0, a1, .95 if i % 2 else .66)
disc(0, 0, 80, "#12151c")
circle(0, 0, 80, 9)
circle(0, 0, 117, 12)
shapes.append("</g>")

# The ring (768, 0, 256 x 256): twenty-four panes round an open middle, for portraits.
shapes.append('<g transform="translate(896 128)">')
for i in range(24):
    a0, a1 = math.tau * i / 24, math.tau * (i + 1) / 24
    wedge(0, 0, 95, 118, a0, a1, 1 if i % 3 == 0 else .82, 3)
circle(0, 0, 95, 7)
circle(0, 0, 121, 8)
shapes.append("</g>")

# The corner (512, 256, 96 x 96): a square with a lozenge set in it.
c = 48
shapes.append('<g transform="translate(512 256)">')
pane([(5, 5), (91, 5), (91, 91), (5, 91)], .5, 5)
for a, b, v in [((c, 15), (81, c), .95), ((81, c), (c, 81), .74), ((c, 81), (15, c), .88), ((15, c), (c, 15), 1)]:
    pane([a, b, (c, c)], v, 2)
lead([(c, 14), (82, c), (c, 82), (14, c)], 6)
lead([(6, 6), (90, 6), (90, 90), (6, 90)], 11)
shapes.append("</g>")

# A gem (640, 256, 96 x 96): a lozenge cut in four, with a bright table in the middle.
shapes.append('<g transform="translate(640 256)">')
for a, b, v in [((48, 8), (84, 48), .85), ((84, 48), (48, 88), .55), ((48, 88), (12, 48), .72), ((12, 48), (48, 8), 1)]:
    pane([a, b, (48, 48)], v, 1.5)
pane([(48, 29), (65, 48), (48, 67), (31, 48)], 1, 2)
lead([(48, 6), (86, 48), (48, 90), (10, 48)], 9)
shapes.append("</g>")


def quarries():
    """Diamonds 64 x 96, four by four, each catching the light a little differently."""
    w, h, n = 64, 96, 4
    out, tones = [], {}
    for row in range(-1, n * 2 + 1):
        for col in range(-1, n + 1):
            x, y = (col + (.5 if row % 2 else 0)) * w, row * h / 2
            tone = tones.setdefault((col % n, row % (n * 2)), rng.uniform(0, 1))
            p = f"{x},{y - h / 2} {x + w / 2},{y} {x},{y + h / 2} {x - w / 2},{y}"
            out.append(f'<polygon points="{p}" fill="#dfe9ff" fill-opacity="{.005 + .05 * tone ** 2:.3f}" stroke="#000" stroke-opacity=".34" stroke-width="2.4"/>')
    return f'<svg width="{w * n}" height="{h * n}" xmlns="http://www.w3.org/2000/svg">{"".join(out)}</svg>', w * n, h * n


if __name__ == "__main__":
    out = sys.argv[1]
    defs = ('<defs><linearGradient id="sheen" x1="0" y1="0" x2=".6" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".55"/>'
            '<stop offset=".4" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".34"/></linearGradient></defs>')
    render(f'<svg width="1024" height="384" xmlns="http://www.w3.org/2000/svg">{defs}{"".join(shapes)}</svg>', 1024, 384, f"{out}/glass.png")
    render(*quarries(), f"{out}/quarry.png")
