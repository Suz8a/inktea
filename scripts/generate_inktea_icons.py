#!/usr/bin/env python3
"""Generate src/components/icons/inkteaIcons.h from assets/inktea-icons/*.svg.

The glyphs are rasterised by headless Chrome (canvas, no extra tools to install) and packed as freeink::Icon
bitmaps: 1 bit per pixel, MSB first, 1 = leave, 0 = black, plus the optical centre row, the same format as
freeink-sdk/libs/assets/Icons/tools/gen_icons.py. Also emits the two 44x24 switch bitmaps (drawn analytically).

Usage: python3 scripts/generate_inktea_icons.py [--chrome PATH] [--threshold N] [--preview DIR]
"""
import argparse
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SVG_DIR = ROOT / "assets/inktea-icons"
MANIFEST = ROOT / "src/components/icons/inkteaIcons.manifest"
OUT = ROOT / "src/components/icons/inkteaIcons.h"
CHROME_DEFAULT = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
STROKE_FOR_SIZE = {28: "2", 32: "1.6", 56: "1.5"}  # 24 px keeps the board's own stroke width

PAGE = """<!doctype html><meta charset="utf-8"><pre id="o">pending</pre><script>
const jobs = %s, T = %d;
(async () => {
  const lines = [];
  for (const j of jobs) {
    const img = new Image();
    img.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(j.svg);
    await img.decode();
    const c = document.createElement('canvas'); c.width = c.height = j.size;
    const x = c.getContext('2d', {willReadFrequently: true});
    x.fillStyle = '#fff'; x.fillRect(0, 0, j.size, j.size);
    x.drawImage(img, 0, 0, j.size, j.size);
    const d = x.getImageData(0, 0, j.size, j.size).data;
    let s = '';
    for (let i = 0; i < j.size * j.size; i++) s += (d[i * 4] * 0.299 + d[i * 4 + 1] * 0.587 + d[i * 4 + 2] * 0.114) < T ? '1' : '0';
    lines.push(j.key + ' ' + s);
  }
  document.getElementById('o').textContent = 'DONE\\n' + lines.join('\\n');
})();
</script>"""


def parse_manifest():
    base, extra = {}, {}
    for raw in MANIFEST.read_text().splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        name, sizes = [p.strip() for p in line.split(":", 1)]
        sizes = [int(s) for s in sizes.split(",")]
        if name == "@all":
            base = {s: True for s in sizes}
        else:
            extra[name] = sizes
    return sorted(base), extra


def sized_svg(path, size):
    svg = path.read_text()
    svg = re.sub(r'width="24" height="24"', f'width="{size}" height="{size}"', svg, count=1)
    if size in STROKE_FOR_SIZE:
        svg = re.sub(r'stroke-width="[^"]*"', f'stroke-width="{STROKE_FOR_SIZE[size]}"', svg, count=1)
    return svg


def pack(bits, size):
    data, sum_y, count = [], 0, 0
    for y in range(size):
        for xb in range(0, size, 8):
            byte = 0
            for b in range(8):
                x = xb + b
                white = 1
                if x < size and bits[y * size + x] == "1":
                    white = 0
                    sum_y += y
                    count += 1
                byte |= white << (7 - b)
            data.append(byte)
    return data, (round(sum_y / count) if count else size // 2)


def switch_bitmap(on):
    """44x24 pill: 2 px border, radius 12; inside a 16 px dot (2 px ring when off, solid when on)."""
    w, h = 44, 24
    px = [[0] * w for _ in range(h)]

    def in_round(x, y, x0, y0, rw, rh, r):
        cx = min(max(x + 0.5, x0 + r), x0 + rw - r)
        cy = min(max(y + 0.5, y0 + r), y0 + rh - r)
        return (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r and x0 <= x + 0.5 <= x0 + rw and y0 <= y + 0.5 <= y0 + rh

    dot_x = 24 if on else 4
    for y in range(h):
        for x in range(w):
            ink = in_round(x, y, 0, 0, w, h, 12) and not in_round(x, y, 2, 2, w - 4, h - 4, 10)
            d2 = (x + 0.5 - (dot_x + 8)) ** 2 + (y + 0.5 - 12) ** 2
            if on:
                ink = ink or d2 <= 64
            else:
                ink = ink or (d2 <= 64 and d2 > 36)
            px[y][x] = 1 if ink else 0
    bits = "".join(str(v) for row in px for v in row)
    data, sum_y, count = [], 0, 0
    for y in range(h):
        for xb in range(0, w, 8):
            byte = 0
            for b in range(8):
                x = xb + b
                white = 1
                if x < w and px[y][x]:
                    white = 0
                    sum_y += y
                    count += 1
                byte |= white << (7 - b)
            data.append(byte)
    return data, (round(sum_y / count) if count else h // 2)


def fmt_array(name, data):
    body = ", ".join(f"0x{b:02X}" for b in data)
    return f"inline constexpr uint8_t {name}[] = {{{body}}};"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--chrome", default=CHROME_DEFAULT)
    ap.add_argument("--threshold", type=int, default=140, help="luminance below this (on white) counts as ink")
    ap.add_argument("--preview", help="write one ASCII preview file per size into this directory")
    args = ap.parse_args()
    base_sizes, extra = parse_manifest()
    slugs = sorted(p.stem for p in SVG_DIR.glob("*.svg"))
    unknown = set(extra) - set(slugs)
    if unknown:
        sys.exit(f"manifest names without an SVG: {sorted(unknown)}")
    jobs = []
    for slug in slugs:
        for size in sorted(set(base_sizes) | set(extra.get(slug, []))):
            jobs.append({"key": f"{slug}/{size}", "size": size, "svg": sized_svg(SVG_DIR / f"{slug}.svg", size)})
    with tempfile.TemporaryDirectory() as tmp:
        page = Path(tmp) / "raster.html"
        page.write_text(PAGE % (json.dumps(jobs), args.threshold))
        dom = subprocess.run(
            [args.chrome, "--headless=new", "--disable-gpu", "--allow-file-access-from-files",
             "--virtual-time-budget=60000", "--dump-dom", f"file://{page}"],
            capture_output=True, text=True, timeout=180).stdout
    m = re.search(r'<pre id="o">DONE\n(.*?)</pre>', dom, re.S)
    if not m:
        sys.exit("rasteriser did not finish; is Chrome available? (--chrome PATH)")
    raster = dict(line.split(" ", 1) for line in m.group(1).strip().splitlines())
    out = ["#pragma once", "", '#include "Icon.h"', "",
           "// Generated by scripts/generate_inktea_icons.py from assets/inktea-icons/*.svg. Do not edit.",
           f"// Glyphs: {len(slugs)}. Bitmaps: {len(jobs)} (+2 switches).", ""]
    total = 0
    for slug in slugs:
        out.append(f"// {slug}")
        for size in sorted(set(base_sizes) | set(extra.get(slug, []))):
            data, centre = pack(raster[f"{slug}/{size}"], size)
            total += len(data)
            out.append(fmt_array(f"icon_ik_{slug}_{size}_bits", data))
            out.append(f"inline constexpr freeink::Icon icon_ik_{slug}_{size} = {{{size}, {size}, {centre}, icon_ik_{slug}_{size}_bits}};")
        out.append("")
    out.append("// Switch bitmaps, 44x24: off = hollow dot on the left, on = filled dot on the right.")
    for name, on in (("off", False), ("on", True)):
        data, centre = switch_bitmap(on)
        total += len(data)
        out.append(fmt_array(f"icon_ik_switch_{name}_bits", data))
        out.append(f"inline constexpr freeink::Icon icon_ik_switch_{name} = {{44, 24, {centre}, icon_ik_switch_{name}_bits}};")
    OUT.write_text("\n".join(out) + "\n")
    print(f"wrote {OUT.relative_to(ROOT)}: {len(slugs)} glyphs, {len(jobs)} bitmaps, {total} bytes of bit data")
    if args.preview:
        pdir = Path(args.preview)
        pdir.mkdir(parents=True, exist_ok=True)
        for key, bits in raster.items():
            slug, size = key.split("/")
            size = int(size)
            rows = ["".join("#" if bits[y * size + x] == "1" else "." for x in range(size)) for y in range(size)]
            (pdir / f"{slug}_{size}.txt").write_text("\n".join(rows) + "\n")


main()
