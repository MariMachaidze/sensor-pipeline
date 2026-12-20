#!/usr/bin/env python3
"""Day 3 step 5: how old are the boxes, and where did the extra pictures go?

Left:  camera -> boxes sent for every checked picture, over the run (one line per way).
Right: the median, what it is made of, and how many pictures were thrown out (and by whom).

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/plot_age.py results/step5 results/step5/age.png
"""
import csv
import os
import statistics
import sys

import matplotlib

matplotlib.use('Agg')                 # no screen in a container: draw straight to a file
import matplotlib.pyplot as plt

INK, INK_2, GRID = '#191919', '#666666', '#e6e6e6'
# Colour = which way, in both panels. Grey = the old way (step 4), for comparison.
RUNS = [('no_queue', 'no queue (step 4 way)', '#9c9c9c'),
        ('5_seats', 'our queue, 5 seats', '#f47230'),
        ('1_seat', 'our queue, 1 seat', '#257de0')]
PARTS = ('travel_ms', 'queue_ms', 'preprocess_ms', 'inference_ms', 'postprocess_ms', 'publish_ms')


def read(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def style(ax):
    ax.spines[['top', 'right', 'left']].set_visible(False)
    ax.spines['bottom'].set_color(GRID)
    ax.tick_params(colors=INK_2, length=0)
    ax.set_axisbelow(True)


def age_panel(ax, runs):
    ends = []
    for key, label, colour in RUNS:
        rows = runs[key]['rows']
        t = [float(r['at_s']) for r in rows]
        age = [sum(float(r[p]) for p in PARTS) for r in rows]
        ax.plot(t, age, color=colour, linewidth=1.6, zorder=3 if key == '1_seat' else 2)
        ends.append([statistics.median(age[-30:]), label, colour, t[-1]])
    # Name each line at its right end; push labels apart so they never sit on top of each other.
    ends.sort(key=lambda e: e[0])
    gap = (ax.get_ylim()[1] - ax.get_ylim()[0]) * 0.07
    for i in range(1, len(ends)):
        ends[i][0] = max(ends[i][0], ends[i - 1][0] + gap)
    x_end = max(e[3] for e in ends)
    for y, label, colour, _ in ends:
        ax.plot([x_end + 0.25], [y], 'o', color=colour, markersize=8, clip_on=False)
        ax.text(x_end + 0.5, y, label, va='center', color=INK, fontsize=10)
    ax.set_xlim(0, x_end * 1.35)
    ax.set_ylim(bottom=0)
    ax.yaxis.grid(True, color=GRID, linewidth=1)
    ax.set_xlabel('seconds into the run', color=INK_2)
    ax.set_ylabel('camera -> boxes sent, ms (lower = fresher)', color=INK_2)
    ax.set_title('Age of the boxes, every checked picture', loc='left', color=INK, fontsize=12)
    style(ax)


def summary_panel(ax, runs, pictures):
    for y, (key, label, colour) in enumerate(RUNS):
        rows = runs[key]['rows']
        med = lambda col: statistics.median(float(r[col]) for r in rows)
        total = statistics.median(sum(float(r[p]) for p in PARTS) for r in rows)
        model = med('preprocess_ms') + med('inference_ms') + med('postprocess_ms') + med('publish_ms')
        p = pictures[key]
        lost_in_ros = int(p['sent']) - int(p['reached'])
        thrown = int(p['thrown_by_us'])
        ax.barh(y, total, height=0.55, color=colour, edgecolor='white', linewidth=2)
        ax.text(total + 6, y - 0.17, f'{total:.0f} ms', va='center', color=INK, fontsize=11, fontweight='bold')
        ax.text(total + 6, y + 0.1,
                f'travel {med("travel_ms"):.0f} + our queue {med("queue_ms"):.0f} + model and send {model:.0f}',
                va='center', color=INK_2, fontsize=9)
        ax.text(total + 6, y + 0.33,
                f'not checked {lost_in_ros + thrown}: {lost_in_ros} lost inside ROS, {thrown} thrown out by us  |  '
                f'{runs[key]["rate"]:.1f} checked/s', va='center', color=INK_2, fontsize=9)
    ax.set_yticks(range(len(RUNS)), [label for _, label, _ in RUNS], color=INK)
    ax.invert_yaxis()
    biggest = max(statistics.median(sum(float(r[p]) for p in PARTS) for r in runs[k]['rows']) for k, _, _ in RUNS)
    ax.set_xlim(0, biggest * 2.6)
    ax.xaxis.grid(True, color=GRID, linewidth=1)
    ax.set_xlabel('median camera -> boxes sent, ms', color=INK_2)
    ax.set_title('Where the time and the extra pictures went', loc='left', color=INK, fontsize=12)
    style(ax)


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    folder, out = sys.argv[1:]
    runs = {}
    for key, _, _ in RUNS:
        rows = read(os.path.join(folder, f'live_{key}.csv'))
        seconds = float(rows[-1]['at_s'])           # first picture -> last picture
        runs[key] = {'rows': rows, 'rate': (len(rows) - 1) / seconds if seconds else 0}
    pictures = {r['run']: r for r in read(os.path.join(folder, 'pictures.csv'))}
    fig, (left, right) = plt.subplots(1, 2, figsize=(15, 5), gridspec_kw={'width_ratios': [1.15, 1]})
    age_panel(left, runs)
    summary_panel(right, runs, pictures)
    fig.tight_layout()
    fig.savefig(out, dpi=130, facecolor='white')
    print(f'saved {out}')


if __name__ == '__main__':
    main()
