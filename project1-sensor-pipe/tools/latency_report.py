#!/usr/bin/env python3
"""Day 2 step 13: latency report for the step 10 measurements.

Reads every <mode>_<size>.csv in a results folder (one row per message: number, delay_us),
prints average, p50, p95, p99 and worst for each run, checks them against the numbers the
C++ program printed itself (results.txt), and can draw a chart for one message size.

Usage (inside the robot-ros container, from the project1-sensor-pipe folder):
    python3 tools/latency_report.py results/latency
    python3 tools/latency_report.py results/latency --size 1048576 --chart results/latency/percentiles.svg
"""
import argparse
import csv
import math
import pathlib
import re
import sys

MODES = {'processes': ('#257de0', 'two programs'),          # color, name (same as the step 10 chart)
         'together': ('#f47230', 'one program, copies'),
         'zerocopy': ('#00b894', 'one program, zero-copy')}
FILE_NAME = re.compile(r'^(processes|together|zerocopy)_(\d+)\.csv$')
RESULT_LINE = re.compile(r'RESULT\s+(\w+)\s+(\d+) bytes.*average\s+([\d.]+) us.*worst\s+([\d.]+) us')


def percentile(values, p):
    """The value that p% of the values are at or below ("nearest rank").

    With 100 values: p50 = the 50th smallest, p95 = the 95th, p99 = the 99th, p100 = the largest.
    """
    if not values:
        raise ValueError('no values')
    if not 0 < p <= 100:
        raise ValueError('p must be more than 0 and at most 100')
    ordered = sorted(values)                       # a sorted COPY: the caller's list stays as it was
    rank = math.ceil(p * len(ordered) / 100)       # multiply first: 0.07 * 100 is 7.000000000000001
    return ordered[rank - 1]                       # rank counts from 1, list positions from 0


def summarize(delays):
    return {'n': len(delays), 'average': sum(delays) / len(delays), 'p50': percentile(delays, 50),
            'p95': percentile(delays, 95), 'p99': percentile(delays, 99), 'worst': max(delays)}


def read_runs(folder):
    """{(mode, size_bytes): [(message number, delay_us), ...]} from every <mode>_<size>.csv."""
    runs = {}
    for path in sorted(pathlib.Path(folder).glob('*.csv')):
        match = FILE_NAME.match(path.name)
        if not match:
            continue                               # some other CSV: not ours
        with path.open() as f:
            rows = [(int(row['number']), float(row['delay_us'])) for row in csv.DictReader(f)]
        runs[(match[1], int(match[2]))] = rows
    return runs


def read_cpp_results(path):
    """{(mode, size_bytes): (average, worst)} from the RESULT lines the C++ sink printed in step 10."""
    results = {}
    for line in pathlib.Path(path).read_text().splitlines():
        match = RESULT_LINE.search(line)
        if match:
            results[(match[1], int(match[2]))] = (float(match[3]), float(match[4]))
    return results


def check_against_cpp(runs, cpp, tolerance_us=0.2):
    """Problems found when comparing with the C++ numbers ([] = everything matches).

    Tolerance: C++ printed 1 decimal, and the CSV files keep 6 digits of each delay.
    """
    problems = []
    for key, rows in sorted(runs.items()):
        if key not in cpp:
            problems.append(f'{key}: missing from results.txt')
            continue
        ours = summarize([delay for _, delay in rows])
        average, worst = cpp[key]
        if abs(ours['average'] - average) > tolerance_us or abs(ours['worst'] - worst) > tolerance_us:
            problems.append(f'{key}: we get average {ours["average"]:.1f} worst {ours["worst"]:.1f}, '
                            f'C++ printed {average} and {worst}')
    return problems


def size_label(n):
    return f'{n // 1048576} MB' if n >= 1048576 else f'{n // 1024} KB'


def time_label(us):
    return f'{us:g} us' if us < 1000 else f'{us / 1000:g} ms'


def table(runs):
    lines = [f'{"mode":10} {"size":>6} {"n":>4} {"average":>9} {"p50":>9} {"p95":>9} {"p99":>9} {"worst":>9}'
             f'  slowest message   (all times in microseconds)']
    for (mode, size), rows in sorted(runs.items(), key=lambda kv: (kv[0][1], list(MODES).index(kv[0][0]))):
        s = summarize([delay for _, delay in rows])
        slowest = max(rows, key=lambda row: row[1])[0]
        lines.append(f'{mode:10} {size_label(size):>6} {s["n"]:4} {s["average"]:9.1f} {s["p50"]:9.1f} '
                     f'{s["p95"]:9.1f} {s["p99"]:9.1f} {s["worst"]:9.1f}  #{slowest}')
    return '\n'.join(lines)


def chart(runs, size):
    """SVG: for one message size, what % of messages arrived within X (one line per mode).

    Read a percentile off it: go up to 95%, go right until you hit a line: that X is its p95.
    """
    W, H, LEFT, TOP = 620, 340, 70, 110
    lines = {mode: sorted(delay for _, delay in runs[(mode, size)]) for mode in MODES if (mode, size) in runs}
    if not lines:
        raise ValueError(f'no runs with size {size}')
    everything = [d for ds in lines.values() for d in ds]
    low, high = math.floor(math.log10(min(everything))), math.ceil(math.log10(max(everything)))

    def px(us):
        return LEFT + (math.log10(us) - low) / (high - low) * W

    def py(percent):
        return TOP + H - percent / 100 * H

    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{LEFT + W + 40}" height="{TOP + H + 60}" '
           f'font-family="Helvetica, Arial, sans-serif">', '<rect width="100%" height="100%" fill="#fff"/>',
           f'<text x="{LEFT}" y="28" font-size="17" font-weight="bold" fill="#191919">'
           f'How many {size_label(size)} messages arrived within X</text>',
           f'<text x="{LEFT}" y="48" font-size="12" fill="#666">Each line climbs from 0% to 100% of its messages. '
           f'To read p95: go up to p95, then right until you hit the line.</text>',
           f'<text x="{LEFT}" y="64" font-size="12" fill="#666">Log scale: each grid line is 10x the one before.</text>']
    legend_x = LEFT
    for mode, (color, name) in MODES.items():           # legend, one row above the plot
        if mode in lines:
            out.append(f'<circle cx="{legend_x + 5}" cy="84" r="5" fill="{color}"/>'
                       f'<text x="{legend_x + 15}" y="88" font-size="12" fill="#191919">{name}</text>')
            legend_x += 30 + 7 * len(name)
    for p in range(low, high + 1):                       # vertical grid: 10 us, 100 us, 1 ms, ...
        out.append(f'<line x1="{px(10 ** p):.1f}" y1="{TOP}" x2="{px(10 ** p):.1f}" y2="{TOP + H}" stroke="#e7e7e7"/>'
                   f'<text x="{px(10 ** p):.1f}" y="{TOP + H + 18}" font-size="11" fill="#666" '
                   f'text-anchor="middle">{time_label(10 ** p)}</text>')
    for percent, name in ((0, '0%'), (50, 'p50'), (95, 'p95'), (99, 'p99'), (100, '')):   # 100% unlabeled: no room
        dash = '' if percent in (0, 100) else ' stroke-dasharray="4 3"'
        out.append(f'<line x1="{LEFT}" y1="{py(percent):.1f}" x2="{LEFT + W}" y2="{py(percent):.1f}" '
                   f'stroke="#c2c2c2"{dash}/><text x="{LEFT - 8}" y="{py(percent) + 4:.1f}" font-size="11" '
                   f'fill="#666" text-anchor="end">{name}</text>')
    out.append(f'<text x="{LEFT + W / 2}" y="{TOP + H + 40}" font-size="11" fill="#666" '
               f'text-anchor="middle">delay (log scale)</text>')
    for mode, delays in lines.items():                   # a staircase: one step up per message
        color, name = MODES[mode]
        n, points = len(delays), [f'{px(delays[0]):.1f},{py(0):.1f}']
        for i, d in enumerate(delays, start=1):
            points.append(f'{px(d):.1f},{py((i - 1) / n * 100):.1f} {px(d):.1f},{py(i / n * 100):.1f}')
        out.append(f'<polyline points="{" ".join(points)}" fill="none" stroke="{color}" stroke-width="2">'
                   f'<title>{name}: p50 {percentile(delays, 50):.0f} us, p95 {percentile(delays, 95):.0f} us, '
                   f'p99 {percentile(delays, 99):.0f} us</title></polyline>')
    out.append('</svg>')
    return '\n'.join(out)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('folder', help='folder with the step 10 CSV files and results.txt')
    parser.add_argument('--size', type=int, default=1048576, help='message size for the chart (bytes)')
    parser.add_argument('--chart', help='write the chart here (an .svg file)')
    args = parser.parse_args(argv)

    runs = read_runs(args.folder)
    if not runs:
        sys.exit(f'no <mode>_<size>.csv files in {args.folder}')
    print(table(runs))

    cpp_file = pathlib.Path(args.folder) / 'results.txt'
    if cpp_file.exists():
        problems = check_against_cpp(runs, read_cpp_results(cpp_file))
        print(f'\nCheck against the C++ printout: {len(runs) - len(problems)}/{len(runs)} runs match')
        for problem in problems:
            print('  MISMATCH', problem)
    if args.chart:
        pathlib.Path(args.chart).write_text(chart(runs, args.size))
        print(f'Chart for {size_label(args.size)}: {args.chart}')


if __name__ == '__main__':
    main()
