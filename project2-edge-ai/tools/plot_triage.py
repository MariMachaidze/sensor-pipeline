#!/usr/bin/env python3
"""Day 3 step 11: each planted problem next to the original recording: its fingerprint.

fingerprints.png, one panel per planted problem (grey = original, blue = planted, shaded = when):
  missing, stopped    every message of that topic as a line, by when it was recorded
  late, clock_ahead   recorded - stamp of every message (how long after it was made it was recorded)

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/plot_triage.py signals_original.csv signals_planted.csv planted.json fingerprints.png
"""
import csv
import json
import sys
from collections import defaultdict

import matplotlib

matplotlib.use('Agg')                 # no screen in a container: draw straight to a file
import matplotlib.pyplot as plt

INK, INK_2, GRID, AXIS = '#191919', '#666666', '#e7e7e7', '#c2c2c2'
ORIGINAL, PLANTED, SHADE = '#9c9c9c', '#257de0', '#f1f1f1'


def read(path):
    topics = defaultdict(lambda: ([], []))
    with open(path) as f:
        for row in csv.DictReader(f):
            times, stamps = topics[row['topic']]
            times.append(float(row['recorded_s']))
            if row['stamp_s']:
                stamps.append(float(row['stamp_s']))
    return topics


def style(ax):
    ax.spines[['top', 'right', 'left']].set_visible(False)
    ax.spines['bottom'].set_color(AXIS)
    ax.tick_params(colors=INK_2, length=0)
    ax.set_axisbelow(True)


def ticks(ax, original, planted, problem):
    """Two rows of messages: original on top, planted below."""
    for y, (times, _), colour in ((1, original, ORIGINAL), (0, planted, PLANTED)):
        ax.vlines(times, y - 0.3, y + 0.3, color=colour, linewidth=1.1)
    ax.set_yticks([1, 0], [f'original\n{len(original[0])} messages', f'planted\n{len(planted[0])} messages'],
                  color=INK, fontsize=10)
    ax.set_ylim(-0.6, 1.6)
    ax.set_xlim(0, 5.0)


def delays(ax, original, planted, problem):
    """recorded - stamp, in ms, for every message: original and planted."""
    lines = {}
    for (times, stamps), colour, name in ((original, ORIGINAL, 'original'), (planted, PLANTED, 'planted')):
        ms = [(t - s) * 1e3 for t, s in zip(times, stamps)]
        ax.plot(times, ms, color=colour, linewidth=2, marker='o', markersize=3)
        lines[name] = (times, ms)
    if problem['kind'] == 'late':                       # both lines end at the same place: label them in the window
        middle = (problem['start'] + problem['end']) / 2
        top = max(lines['planted'][1])
        ax.text(middle, top + 8, f'planted: held back {problem["delay"] * 1e3:.0f} ms', ha='center', va='bottom',
                color=INK, fontsize=9.5)
        ax.text(middle, 38, 'original', ha='center', va='top', color=INK, fontsize=9.5)
        ax.set_ylim(0, top * 1.18)
    else:
        for name, (times, ms) in lines.items():
            ax.text(times[-1] + 0.08, ms[-1], name, va='center', color=INK, fontsize=9.5)
        ax.axhline(0, color=INK_2, linewidth=0.8, linestyle=(0, (4, 3)))
        ax.set_ylim(min(lines['planted'][1]) - 40, 160)
        ax.text(0.05, 75, 'above 0: recorded after it was made', color=INK_2, fontsize=8.5, va='bottom')
        ax.text(0.05, -15, 'below 0: recorded BEFORE it was made: impossible, so a clock is wrong',
                color=INK_2, fontsize=8.5, va='top')
    ax.set_ylabel('recorded - stamp, ms', color=INK_2, fontsize=9.5)
    ax.grid(axis='y', color=GRID, linewidth=0.8)
    ax.set_xlim(0, 5.45)


def main():
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    original, planted = read(sys.argv[1]), read(sys.argv[2])
    key = json.load(open(sys.argv[3]))

    fig, axes = plt.subplots(2, 2, figsize=(15, 7.6), gridspec_kw={'hspace': 0.62, 'wspace': 0.22})
    for ax, problem in zip(axes.flat, key):
        topic = problem['topic']
        if problem['kind'] != 'clock_ahead':           # the clock problem lasts the whole bag: no shading
            ax.axvspan(problem['start'], problem['end'], color=SHADE, linewidth=0, zorder=0)
            ax.text((problem['start'] + problem['end']) / 2, 1.0, 'planted here', transform=ax.get_xaxis_transform(),
                    ha='center', va='bottom', color=INK_2, fontsize=8.5)
        draw = ticks if problem['kind'] in ('missing', 'stopped') else delays
        draw(ax, original[topic], planted[topic], problem)
        ax.set_title(f'{problem["kind"].upper().replace("_", " ")}   {topic}\n{problem["story"]}', loc='left',
                     color=INK, fontsize=10.5, pad=16)
        ax.set_xlabel('seconds after the bag starts (recorded clock)', color=INK_2, fontsize=9)
        style(ax)
    fig.savefig(sys.argv[4], dpi=130, facecolor='white', bbox_inches='tight')
    print(f'Picture: {sys.argv[4]}')


if __name__ == '__main__':
    main()
