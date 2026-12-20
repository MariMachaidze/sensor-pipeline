#!/usr/bin/env python3
"""Day 3 step 4: the per-stage chart.

Left:  the model alone, inference time for 1-8 threads (where the speed comes from).
Right: live camera -> detector, where one picture's time goes (median of each stage).

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/plot_stages.py results/step4/threads.csv results/step4/live_default_threads.csv \
        results/step4/live_4_threads.csv results/step4/stages.png
"""
import csv
import statistics
import sys

import matplotlib

matplotlib.use('Agg')                 # no screen in a container: draw straight to a file
import matplotlib.pyplot as plt

INK, INK_2, GRID = '#191919', '#666666', '#e6e6e6'
BLUE, ORANGE, AQUA, GREY = '#257de0', '#f47230', '#00b894', '#c4c4c4'


def read(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def medians(rows):
    m = lambda key: statistics.median(float(r[key]) for r in rows)
    if 'waited_ms' in rows[0]:
        waited = m('waited_ms')
    else:   # step 5 node: waited is split into travel + our queue
        waited = statistics.median(float(r['travel_ms']) + float(r['queue_ms']) for r in rows)
    return {'waited': waited, 'inference': m('inference_ms'),
            'other': m('preprocess_ms') + m('postprocess_ms') + m('publish_ms')}


def style(ax):
    ax.spines[['top', 'right', 'left']].set_visible(False)
    ax.spines['bottom'].set_color(GRID)
    ax.tick_params(colors=INK_2, length=0)
    ax.set_axisbelow(True)


def threads_panel(ax, rows):
    labels = [r['threads'] for r in rows]
    values = [float(r['inference_ms']) for r in rows]
    best = values.index(min(values))
    colours = [BLUE if i == best else GREY for i in range(len(values))]
    ax.bar(labels, values, color=colours, width=0.6, edgecolor='white', linewidth=2)
    ax.yaxis.grid(True, color=GRID, linewidth=1)
    for i in (best, len(values) - 1):          # label only the best and the default
        ax.annotate(f'{values[i]:.0f} ms', (i, values[i]), textcoords='offset points', xytext=(0, 4),
                    ha='center', color=INK, fontsize=10, fontweight='bold' if i == best else 'normal')
    ax.set_xlabel('model threads', color=INK_2)
    ax.set_ylabel('inference per picture, ms (lower = faster)', color=INK_2)
    ax.set_title('Model alone: more threads is not always faster', loc='left', color=INK, fontsize=12)
    style(ax)


def live_panel(ax, runs):
    parts = [('waited', 'waited in queue', BLUE), ('inference', 'inference', ORANGE),
             ('other', 'pre + post + publish', AQUA)]
    names = list(runs)
    for y, name in enumerate(names):
        left = 0
        for key, label, colour in parts:
            width = runs[name]['m'][key]
            ax.barh(y, width, left=left, height=0.5, color=colour, edgecolor='white', linewidth=2,
                    label=label if y == 0 else None)
            if width > 25:                     # a number inside only when it fits
                ax.text(left + width / 2, y, f'{width:.0f}', ha='center', va='center', color='white',
                        fontsize=10, fontweight='bold')
            left += width
        ax.text(left + 4, y, f'{left:.0f} ms\n{runs[name]["rate"]:.1f} pictures/s checked',
                va='center', color=INK, fontsize=9)
    ax.set_yticks(range(len(names)), names, color=INK)
    ax.invert_yaxis()
    ax.set_xlim(0, max(sum(r['m'].values()) for r in runs.values()) * 1.45)
    ax.xaxis.grid(True, color=GRID, linewidth=1)
    ax.set_xlabel('ms from camera to boxes sent (median of each stage)', color=INK_2)
    ax.set_title('Live, camera 30/s -> detector: where one picture\'s time goes', loc='left',
                 color=INK, fontsize=12)
    ax.legend(loc='lower right', frameon=False, labelcolor=INK, fontsize=9)
    style(ax)


def main():
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    threads_csv, default_csv, four_csv, out = sys.argv[1:]
    runs = {}
    for name, path in (('default threads', default_csv), ('4 threads', four_csv)):
        rows = read(path)
        seconds = float(rows[-1]['at_s'])            # first picture -> last picture
        runs[name] = {'m': medians(rows), 'rate': (len(rows) - 1) / seconds if seconds else 0}
    fig, (left, right) = plt.subplots(1, 2, figsize=(14, 4.8), gridspec_kw={'width_ratios': [1, 1.4]})
    threads_panel(left, read(threads_csv))
    live_panel(right, runs)
    fig.tight_layout()
    fig.savefig(out, dpi=130, facecolor='white')
    print(f'saved {out}')


if __name__ == '__main__':
    main()
