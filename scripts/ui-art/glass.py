"""Shared pieces for drawing stained glass as SVG, and for turning it into pictures with Microsoft Edge."""

import colorsys
import math
import pathlib
import random
import subprocess
import tempfile

EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"


def mix(a, b, t):
    a, b = (tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) for c in (a, b))
    return "#%02x%02x%02x" % tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def ramp(stops, t):
    """A colour from [(at, colour), ...]."""
    for (a, ca), (b, cb) in zip(stops, stops[1:]):
        if t <= b:
            return mix(ca, cb, max(0, (t - a) / (b - a)))
    return stops[-1][1]


def jitter(colour, rng, light=0.06, hue=0.012):
    r, g, b = (int(colour[i:i + 2], 16) / 255 for i in (1, 3, 5))
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    l = min(1, max(0, l + rng.uniform(-light, light)))
    rgb = colorsys.hls_to_rgb((h + rng.uniform(-hue, hue)) % 1, l, s)
    return "#%02x%02x%02x" % tuple(round(c * 255) for c in rgb)


def points(pts):
    return " ".join(f"{x:.1f},{y:.1f}" for x, y in pts)


def render(body, width, height, out, transparent=True):
    """Draws an SVG/HTML body at exactly width x height pixels."""
    page = (f"<!doctype html><meta charset=utf-8><style>*{{margin:0;padding:0}}html,body{{width:{width}px;height:{height}px;"
            f"overflow:hidden;background:{'transparent' if transparent else '#000'}}}svg{{display:block}}</style>{body}")
    out = pathlib.Path(out).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    out.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        src = pathlib.Path(tmp) / "art.html"
        src.write_text(page, encoding="utf-8")
        subprocess.run([EDGE, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
                        "--allow-file-access-from-files", f"--user-data-dir={tmp}/profile", "--default-background-color=00000000",
                        f"--window-size={width},{height}", "--virtual-time-budget=3000", f"--screenshot={out}", src.as_uri()],
                       check=True, capture_output=True, timeout=90)
    if not out.exists():
        raise RuntimeError(f"Edge drew nothing for {out}")
