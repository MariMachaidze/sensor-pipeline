#!/usr/bin/env python3
"""Day 2 step 10: draws the RESULT lines of latency_table.sh as a chart (an SVG file).

Two panels side by side: average delay (left) and worst delay (right), one line per mode.
The up axis is a log scale: each grid line is 10 times the one below it, so 30 us and
7000 us both fit on one picture.

Usage: draw_latency results.txt latency.svg
"""
import math
import re
import sys

LINE = re.compile(r'RESULT\s+(\w+)\s+(\d+) bytes\s+got\s+(\d+)/(\d+)\s+average\s+([\d.]+) us'
                  r'\s+median\s+([\d.]+) us\s+worst\s+([\d.]+) us')
MODES = {'processes': ('#257de0', 'two programs'),         # color, label
         'together': ('#f47230', 'one program, copies'),
         'zerocopy': ('#00b894', 'one program, zero-copy')}
INK, INK2, GRID, AXIS = '#191919', '#666666', '#e7e7e7', '#c2c2c2'
W, H = 300, 300            # size of one panel's plot area, in pixels
LEFT, TOP, GAP = 70, 80, 190


def read(path):
    """{mode: {size: (average, worst)}} from the RESULT lines."""
    data = {}
    with open(path) as f:
        for line in f:
            m = LINE.search(line)
            if m:
                mode, size, avg, worst = m[1], int(m[2]), float(m[5]), float(m[7])
                data.setdefault(mode, {})[size] = (avg, worst)
    return data


def size_label(n):
    return f'{n // 1048576} MB' if n >= 1048576 else f'{n // 1024} KB'


def time_label(us):
    return f'{us:g} us' if us < 1000 else f'{us / 1000:g} ms'


def panel(x0, title, which, data, sizes, low, high):
    """One plot: x = message size (evenly spaced), y = delay on a log scale from 10^low to 10^high."""
    def px(i):
        return x0 + (i + 0.5) * W / len(sizes)

    def py(us):
        return TOP + H - (math.log10(us) - low) / (high - low) * H

    out = [f'<text x="{x0}" y="{TOP - 14}" font-size="14" font-weight="bold" fill="{INK}">{title}</text>']
    for p in range(low, high + 1):                       # grid lines at 10 us, 100 us, 1 ms...
        y = py(10 ** p)
        out.append(f'<line x1="{x0}" y1="{y:.1f}" x2="{x0 + W}" y2="{y:.1f}" stroke="{GRID}"/>'
                   f'<text x="{x0 - 8}" y="{y + 4:.1f}" font-size="11" fill="{INK2}" '
                   f'text-anchor="end">{time_label(10 ** p)}</text>')
    out.append(f'<line x1="{x0}" y1="{TOP + H}" x2="{x0 + W}" y2="{TOP + H}" stroke="{AXIS}"/>')
    for i, s in enumerate(sizes):
        out.append(f'<text x="{px(i):.1f}" y="{TOP + H + 18}" font-size="11" fill="{INK2}" '
                   f'text-anchor="middle">{size_label(s)}</text>')
    out.append(f'<text x="{x0 + W / 2}" y="{TOP + H + 38}" font-size="11" fill="{INK2}" '
               f'text-anchor="middle">message size</text>')

    ends = []                                            # where each line ends, for its name
    for mode, (color, name) in MODES.items():
        points = [(px(i), py(data[mode][s][which]), s) for i, s in enumerate(sizes) if s in data.get(mode, {})]
        if not points:
            continue
        path = ' '.join(f'{x:.1f},{y:.1f}' for x, y, _ in points)
        out.append(f'<polyline points="{path}" fill="none" stroke="{color}" stroke-width="2"/>')
        for x, y, s in points:                           # dots with a white ring; hover shows the value
            value = data[mode][s][which]
            out.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.5" fill="{color}" stroke="#fff" stroke-width="2">'
                       f'<title>{name}, {size_label(s)}: {value:.1f} us</title></circle>')
        ends.append([points[-1][1], color, name, data[mode][points[-1][2]][which]])
    ends.sort()
    for a, b in zip(ends, ends[1:]):                     # push names apart so they don't overlap
        b[0] = max(b[0], a[0] + 28)
    for y, color, name, value in ends:
        shown = f'{value:.0f} us' if value < 1000 else f'{value / 1000:.1f} ms'
        out.append(f'<text x="{x0 + W + 10}" y="{y:.1f}" font-size="11" fill="{INK}">'
                   f'<tspan fill="{color}">&#9679;</tspan> {name}</text>'
                   f'<text x="{x0 + W + 22}" y="{y + 13:.1f}" font-size="11" fill="{INK2}">{shown}</text>')
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    data = read(sys.argv[1])
    if not data:
        sys.exit(f'no RESULT lines in {sys.argv[1]}')
    sizes = sorted({s for runs in data.values() for s in runs})
    values = [v for runs in data.values() for pair in runs.values() for v in pair if v > 0]
    low, high = math.floor(math.log10(min(values))), math.ceil(math.log10(max(values)))

    width = LEFT + 2 * W + GAP + 150
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{TOP + H + 60}" '
           f'font-family="Helvetica, Arial, sans-serif">',
           f'<rect width="100%" height="100%" fill="#ffffff"/>',
           f'<text x="{LEFT}" y="26" font-size="17" font-weight="bold" fill="{INK}">'
           f'How long one message takes, by message size</text>',
           f'<text x="{LEFT}" y="46" font-size="12" fill="{INK2}">100 messages per dot. '
           f'Log scale: each grid line is 10x the one below.</text>']
    svg += panel(LEFT, 'Average', 0, data, sizes, low, high)
    svg += panel(LEFT + W + GAP, 'Worst (slowest of the 100)', 1, data, sizes, low, high)
    svg.append('</svg>')
    with open(sys.argv[2], 'w') as f:
        f.write('\n'.join(svg))
    print(f'wrote {sys.argv[2]}')


if __name__ == '__main__':
    main()
