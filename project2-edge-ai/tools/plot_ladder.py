#!/usr/bin/env python3
"""Day 3 step 6: the optimization ladder chart.

Left:  inference per picture on the 100 robot pictures (lower = faster), with file size and memory.
Right: accuracy on COCO128's labelled pictures (higher = better), with the robot-picture check.

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/plot_ladder.py results/step6/ladder.csv results/step6/coco.csv results/step6/ladder.png
"""
import csv
import sys

import matplotlib

matplotlib.use('Agg')
import matplotlib.pyplot as plt

INK, INK_2, GRID = '#191919', '#666666', '#e6e6e6'
CHOSEN, NOW, OTHER = '#257de0', '#9c9c9c', '#d4d4d4'
CHOSEN_RUNG, NOW_RUNG = 'INT8 static, decode in FP32', 'FP32 + graph optimizations'


def read(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def colour(rung):
    return CHOSEN if rung == CHOSEN_RUNG else NOW if rung == NOW_RUNG else OTHER


def style(ax):
    ax.spines[['top', 'right', 'left']].set_visible(False)
    ax.spines['bottom'].set_color(GRID)
    ax.tick_params(colors=INK_2, length=0)
    ax.set_axisbelow(True)
    ax.xaxis.grid(True, color=GRID, linewidth=1)


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    ladder, coco = read(sys.argv[1]), {r['model']: r for r in read(sys.argv[2])}
    names = [r['rung'] for r in ladder]
    fig, (left, right) = plt.subplots(1, 2, figsize=(15, 4.6), sharey=True)

    speed = [float(r['inference_ms']) for r in ladder]
    left.barh(names, speed, height=0.6, color=[colour(n) for n in names], edgecolor='white', linewidth=2)
    for y, r in enumerate(ladder):
        left.text(float(r['inference_ms']) + 0.6, y - 0.12, f'{float(r["inference_ms"]):.1f} ms', va='center',
                  color=INK, fontsize=10, fontweight='bold' if r['rung'] == CHOSEN_RUNG else 'normal')
        left.text(float(r['inference_ms']) + 0.6, y + 0.2, f'file {float(r["file_mb"]):.1f} MB, memory {r["peak_mb"]} MB',
                  va='center', color=INK_2, fontsize=9)
    left.set_xlim(0, max(speed) * 1.7)
    left.invert_yaxis()                     # first rung on top (the y axis is shared: flip it once)
    left.set_xlabel('inference per picture, ms, median of 100 robot pictures (lower = faster)', color=INK_2)
    left.set_title('Speed', loc='left', color=INK, fontsize=12)
    left.tick_params(axis='y', colors=INK)
    style(left)

    accuracy = [float(coco[r['model']]['map50_95']) if r['model'] in coco else 0 for r in ladder]
    right.barh(names, accuracy, height=0.6, color=[colour(n) for n in names], edgecolor='white', linewidth=2)
    for y, (r, a) in enumerate(zip(ladder, accuracy)):
        found, total = int(r['found_again']), int(r['fp32_boxes'])
        right.text(a + 0.01, y - 0.12, f'{a:.3f}' + ('  broken: finds nothing' if a < 0.01 else ''), va='center',
                   color=INK, fontsize=10, fontweight='bold' if r['rung'] == CHOSEN_RUNG else 'normal')
        right.text(a + 0.01, y + 0.2, f'robot pictures: {found} of {total} FP32 boxes found, {r["extra"]} extra',
                   va='center', color=INK_2, fontsize=9)
    right.set_xlim(0, 1.0)
    right.set_xlabel('mAP50-95 on COCO128 labelled pictures (higher = more accurate)', color=INK_2)
    right.set_title('Accuracy', loc='left', color=INK, fontsize=12)
    style(right)

    fig.suptitle('Optimization ladder, YOLO11n on the CPU (ONNX Runtime, 4 threads)', x=0.01, ha='left',
                 color=INK, fontsize=13)
    fig.tight_layout()
    fig.savefig(sys.argv[3], dpi=130, facecolor='white')
    print(f'saved {sys.argv[3]}')


if __name__ == '__main__':
    main()
