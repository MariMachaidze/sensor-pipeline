#!/usr/bin/env python3
"""Day 3 step 7: the detector on a small budget (2 CPUs, 2 GB), and with its CPU cut while it runs.

budget.png  Left: pictures checked per second (the camera sends 30).  Right: age of the boxes.
            One bar per run; blue = the setup that fits the budget, dark grey = the whole Mac.
cut.png     The cut run over time. Top: age of every checked picture.  Bottom: pictures checked
            per second. The shading shows the CPU limit at that moment (darker = less CPU).

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/plot_budget.py results/step7 results/step7/budget.png results/step7/cut.png
"""
import csv
import os
import statistics
import sys

import matplotlib

matplotlib.use('Agg')                 # no screen in a container: draw straight to a file
import matplotlib.pyplot as plt

INK, INK_2, GRID = '#191919', '#666666', '#e6e6e6'
CHOSEN, WHOLE, OTHER = '#257de0', '#9c9c9c', '#d4d4d4'
BUDGET_RUNS = ['whole_mac', 'default', '2_threads', 'fp32']
PARTS = ('travel_ms', 'queue_ms', 'preprocess_ms', 'inference_ms', 'postprocess_ms', 'publish_ms')
SHADE = {2.0: '#ffffff', 1.0: '#efefef', 0.5: '#dcdcdc'}    # more grey = less CPU


def read(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def style(ax):
    ax.spines[['top', 'right', 'left']].set_visible(False)
    ax.spines['bottom'].set_color(GRID)
    ax.tick_params(colors=INK_2, length=0)
    ax.set_axisbelow(True)


def colour(key):
    return CHOSEN if key == '2_threads' else WHOLE if key == 'whole_mac' else OTHER


def budget_chart(runs, out):
    rows = [runs[k] for k in BUDGET_RUNS]
    fig, (left, right) = plt.subplots(1, 2, figsize=(15, 4.6), sharey=True)
    for y, r in enumerate(rows):
        sent, checked, thrown = int(r['sent']), int(r['checked']), int(r['thrown'])
        rate, age, p95 = float(r['per_second']), float(r['age_median_ms']), float(r['age_p95_ms'])
        windows, paused = int(r['windows'] or 0), int(r['paused_windows'] or 0)
        cpu_per_picture = int(r['cpu_usec']) / 1e3 / max(checked, 1)

        left.barh(y, rate, height=0.55, color=colour(r['run']), edgecolor='white', linewidth=2)
        paper = dict(facecolor='white', edgecolor='none', pad=1)   # text stays readable over the 30 line
        left.text(rate + 0.6, y - 0.12, f'{rate:.1f} per second', va='center', color=INK, fontsize=11,
                  fontweight='bold', bbox=paper)
        left.text(rate + 0.6, y + 0.17, f'thrown out {thrown + sent - int(r["reached"])} of {sent}',
                  va='center', color=INK_2, fontsize=9, bbox=paper)

        right.barh(y, age, height=0.55, color=colour(r['run']), edgecolor='white', linewidth=2)
        right.text(age + 5, y - 0.12, f'{age:.0f} ms   (p95 {p95:.0f})', va='center', color=INK, fontsize=11,
                   fontweight='bold')
        budget = f'allowance used up in {paused} of {windows} windows' if windows else 'no limit'
        right.text(age + 5, y + 0.17, f'CPU {cpu_per_picture:.0f} ms per picture  |  {budget}',
                   va='center', color=INK_2, fontsize=9)

    left.axvline(30, color=INK_2, linewidth=1, linestyle=(0, (4, 3)))
    left.text(30, -0.6, 'camera sends 30', ha='center', color=INK_2, fontsize=9)
    left.set_xlim(0, 48)
    left.set_yticks(range(len(rows)), [r['label'] for r in rows], color=INK)
    left.invert_yaxis()   # once: sharey flips both panels
    left.set_title('Pictures checked per second', loc='left', color=INK, fontsize=12, pad=18)
    left.set_xlabel('pictures per second', color=INK_2)
    right.set_xlim(0, max(float(r['age_median_ms']) for r in rows) * 2.3)
    right.set_title('Age of the boxes (camera -> boxes sent), median', loc='left', color=INK, fontsize=12, pad=18)
    right.set_xlabel('ms (lower = fresher)', color=INK_2)
    for ax in (left, right):
        ax.xaxis.grid(True, color=GRID, linewidth=1)
        style(ax)
    fig.tight_layout()
    fig.savefig(out, dpi=130, facecolor='white')
    print(f'saved {out}')


def segments(rows):
    """Split the run where the CPU limit changed: [(limit, first row, last row), ...]."""
    out = []
    for i, r in enumerate(rows):
        limit = float(r['cpu_limit_cpus'])
        if not out or out[-1][0] != limit:
            out.append([limit, i, i])
        out[-1][2] = i
    return out


def cut_chart(rows, out):
    t = [float(r['at_s']) for r in rows]
    age = [sum(float(r[p]) for p in PARTS) for r in rows]
    # Pictures checked in each whole second of the run (the last second is only partly there: left out).
    per_second = [0] * int(t[-1])
    for x in t:
        if int(x) < len(per_second):
            per_second[int(x)] += 1
    seconds = list(range(len(per_second)))

    fig, (top, bottom) = plt.subplots(2, 1, figsize=(13, 7), sharex=True, gridspec_kw={'hspace': 0.25})
    parts = segments(rows)
    for n, (limit, first, last) in enumerate(parts):
        start = t[first]
        end = t[parts[n + 1][1]] if n + 1 < len(parts) else t[-1]
        middle = (start + end) / 2
        chunk_age = statistics.median(age[first:last + 1])
        chunk_rate = (last - first) / (t[last] - t[first]) if t[last] > t[first] else 0
        for ax in (top, bottom):
            ax.axvspan(start, end, color=SHADE.get(limit, '#e8e8e8'), zorder=0, linewidth=0)
        name = f'{limit:g} CPU' + ('s' if limit != 1 else '')
        top.text(middle, 1.02, name, transform=top.get_xaxis_transform(), ha='center', color=INK, fontsize=11,
                 fontweight='bold')
        top.text(middle, 0.9, f'median {chunk_age:.0f} ms', transform=top.get_xaxis_transform(), ha='center',
                 color=INK_2, fontsize=9)
        bottom.text(middle, 0.06, f'{chunk_rate:.0f} per second', transform=bottom.get_xaxis_transform(),
                    ha='center', color=INK_2, fontsize=9)

    top.plot(t, age, 'o', color=CHOSEN, markersize=2.5, zorder=3)
    top.set_ylim(0, max(age) * 1.25)
    top.set_ylabel('camera -> boxes sent, ms', color=INK_2)
    top.set_title('Age of the boxes, every checked picture', loc='left', color=INK, fontsize=12, pad=24)

    bottom.step(seconds, per_second, where='post', color=CHOSEN, linewidth=2, zorder=3)
    bottom.axhline(30, color=INK_2, linewidth=1, linestyle=(0, (4, 3)))
    bottom.text(t[-1], 31, 'camera sends 30', ha='right', va='bottom', color=INK_2, fontsize=9)
    bottom.set_ylim(0, 36)
    bottom.set_ylabel('pictures checked per second', color=INK_2)
    bottom.set_xlabel('seconds into the run', color=INK_2)
    bottom.set_xlim(0, t[-1])
    for ax in (top, bottom):
        ax.yaxis.grid(True, color=GRID, linewidth=1)
        style(ax)
    fig.savefig(out, dpi=130, facecolor='white', bbox_inches='tight')
    print(f'saved {out}')


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    folder, budget_out, cut_out = sys.argv[1:]
    runs = {r['run']: r for r in read(os.path.join(folder, 'runs.csv'))}
    budget_chart(runs, budget_out)
    cut_chart(read(os.path.join(folder, 'live_cut.csv')), cut_out)


if __name__ == '__main__':
    main()
