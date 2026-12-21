#!/usr/bin/env python3
"""Day 3 step 10: a picture of what the black box bag holds.

timeline.png
  Top left:     every message in the bag, by when it arrived (seconds before the error).
                Grey on the left: the start of the run, which the ring forgot (not in the bag).
  Top right:    the last 1.6 s, zoomed in: the boxes stop, then the monitor sends /error.
  Bottom left:  the pause between one boxes message and the next, on the CAMERA's clock (the
                picture's stamp, as step 9's gap rule). 33 ms = 30 per second; a spike = boxes missing.
  Bottom right: the check.

Usage (edge-export container, project2-edge-ai folder):
    python3 tools/plot_black_box.py results/step10/timeline.csv results/step10/timeline.png [run_s] [window_s]
run_s: how long the pipeline ran before the error (the script kills the detector at 40 s).
"""
import csv
import statistics
import sys
from collections import defaultdict

import matplotlib

matplotlib.use('Agg')                 # no screen in a container: draw straight to a file
import matplotlib.pyplot as plt

INK, INK_2, GRID, AXIS = '#191919', '#666666', '#e7e7e7', '#c2c2c2'
DATA = '#257de0'                      # the messages (the same blue as step 7's chosen setup)
FORGOTTEN = '#f1f1f1'
STATUS = {'OK': '#0aac23', 'WARN': '#fbb315', 'ERROR': '#dc3c3d', 'STALE': '#9c9c9c'}
ROWS = [('/detections', 'boxes\n30 per second'),
        ('/camera/image_raw', 'pictures\n1 per second kept'),
        ('/diagnostics', 'health status\n1 per second')]
ZOOM_S = 1.6


def read(path):
    """Per topic, oldest first: arrival times, camera stamps (or None), notes. x < 0 = before the error."""
    rows = defaultdict(list)
    with open(path) as f:
        for row in csv.DictReader(f):
            stamp = -float(row['stamp_before_error']) if row['stamp_before_error'] else None
            rows[row['topic']].append((-float(row['seconds_before_error']), stamp, row['note']))
    times, stamps, notes = {}, {}, {}
    for topic, found in rows.items():
        found.sort()
        times[topic] = [t for t, _, _ in found]
        stamps[topic] = sorted(s for _, s, _ in found if s is not None)
        notes[topic] = [n for _, _, n in found]
    return times, stamps, notes


def style(ax):
    ax.spines[['top', 'right', 'left']].set_visible(False)
    ax.spines['bottom'].set_color(AXIS)
    ax.tick_params(colors=INK_2, length=0)
    ax.set_axisbelow(True)


def draw_messages(ax, times, notes, big):
    """One row per topic: a thin line per boxes message, a thicker one per picture, a square per status."""
    for y, (topic, _) in enumerate(ROWS):
        x = times.get(topic, [])
        if topic == '/diagnostics':
            ax.scatter(x, [y] * len(x), s=46 if big else 70, marker='s', linewidths=0,
                       c=[STATUS.get(n, INK_2) for n in notes[topic]], zorder=3)
        else:
            ax.vlines(x, y - 0.32, y + 0.32, color=DATA, linewidth=0.55 if topic == '/detections' else 2.2)
    ax.axvline(0, color=INK, linewidth=1.6, zorder=4)
    ax.set_yticks(range(len(ROWS)), [label for _, label in ROWS], color=INK, fontsize=10)
    ax.set_ylim(-0.7, len(ROWS) - 0.35)
    ax.grid(axis='x', color=GRID, linewidth=0.8)
    style(ax)


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    times, stamps, notes = read(sys.argv[1])
    run_s = float(sys.argv[3]) if len(sys.argv) > 3 else 40.0
    window = float(sys.argv[4]) if len(sys.argv) > 4 else 30.0
    reason = notes['/error'][-1] if notes.get('/error') else '?'
    boxes, pictures, health = times['/detections'], times.get('/camera/image_raw', []), times['/diagnostics']

    fig = plt.figure(figsize=(15, 7.4))
    grid = fig.add_gridspec(2, 4, height_ratios=[1.25, 1], width_ratios=[1, 1, 1, 0.95], hspace=0.42, wspace=0.28)
    main_ax, zoom = fig.add_subplot(grid[0, :3]), fig.add_subplot(grid[0, 3])
    pauses_ax, check = fig.add_subplot(grid[1, :3], sharex=main_ax), fig.add_subplot(grid[1, 3])

    # Top left: the whole bag, and the forgotten start of the run.
    for ax in (main_ax, pauses_ax):
        ax.axvspan(-run_s, -window, color=FORGOTTEN, linewidth=0, zorder=0)
    draw_messages(main_ax, times, notes, big=True)
    main_ax.set_xlim(-run_s - 0.5, 1.2)
    main_ax.text(-(run_s + window) / 2, len(ROWS) - 0.5, f'start of the run\nforgotten by the ring\n(not in the bag)',
                 ha='center', va='top', color=INK_2, fontsize=9.5)
    main_ax.text(-window / 2, 1.04, f'in the bag: the last {window:g} s before the error', ha='center',
                 transform=main_ax.get_xaxis_transform(), color=INK, fontsize=10.5, fontweight='bold')
    main_ax.annotate('', xy=(-window, 1.015), xytext=(0, 1.015), xycoords=('data', 'axes fraction'),
                     arrowprops=dict(arrowstyle='<->', color=INK, linewidth=1))
    main_ax.text(-0.25, 2.42, f'/error: "{reason}"', ha='right', va='bottom', color=INK, fontsize=9)
    counts = {level: notes['/diagnostics'].count(level) for level in STATUS if level in notes['/diagnostics']}
    main_ax.text(-window, 2.42, '   ' + ', '.join(f'{level} x{n}' for level, n in counts.items()),
                 ha='left', va='bottom', color=INK_2, fontsize=9)
    main_ax.set_title('Every message in the black box bag, by when it arrived', loc='left', color=INK,
                      fontsize=12, pad=26)
    plt.setp(main_ax.get_xticklabels(), visible=False)

    # Top right: the last 1.6 s.
    draw_messages(zoom, times, notes, big=False)
    zoom.set_xlim(-ZOOM_S, 0.35)
    zoom.set_ylim(-1.25, len(ROWS) - 0.35)          # room under the boxes for their label
    zoom.set_yticklabels([])
    zoom.set_title(f'The last {ZOOM_S:g} s, zoomed in', loc='left', color=INK, fontsize=12, pad=26)
    zoom.set_xlabel('seconds before the error', color=INK_2, fontsize=9.5)
    paper = dict(facecolor='white', edgecolor='none', pad=1.5)
    zoom.annotate(f'last boxes {-boxes[-1]:.2f} s before', xy=(boxes[-1], -0.34), xytext=(boxes[-1], -0.95),
                  ha='right', va='center', color=INK, fontsize=9,
                  arrowprops=dict(arrowstyle='-', color=INK, linewidth=0.8, shrinkA=0, shrinkB=0,
                                  relpos=(1, 0.5)))
    last_pictures = [p for p in pictures if p >= -ZOOM_S]
    if last_pictures:
        zoom.text(last_pictures[-1] + 0.04, 1.0, f'last kept picture\n{-last_pictures[-1]:.2f} s before',
                  va='center', color=INK, fontsize=9, bbox=paper)
    for x, level in zip(health, notes['/diagnostics']):
        if x >= -ZOOM_S:
            zoom.text(x, 2.32, level, ha='center', va='bottom', color=INK, fontsize=9, fontweight='bold',
                      bbox=paper, zorder=5)

    # Bottom left: the pause between boxes messages, on the camera's clock (each boxes message carries
    # its picture's stamp). The arrival clock adds the delivery's own jitter, so step 9 uses this one.
    camera = stamps['/detections']
    gaps = [b - a for a, b in zip(camera, camera[1:])]
    usual = statistics.median(gaps)
    pauses_ax.plot(camera[1:], [g * 1e3 for g in gaps], color=DATA, linewidth=1.4)
    pauses_ax.axhline(usual * 1e3, color=INK_2, linewidth=0.8, linestyle=(0, (4, 3)))
    top = max(gaps) * 1e3
    pauses_ax.text(-window + 0.2, usual * 1e3 + top * 0.08, f'usual: {usual * 1e3:.0f} ms', color=INK_2,
                   fontsize=9, va='bottom', bbox=paper)
    for x, g in zip(camera[1:], gaps):
        if g > 1.5 * usual:                           # a gap, by step 9's rule
            missing = round(g / usual) - 1
            pauses_ax.text(x, g * 1e3 + top * 0.04, f'{g * 1e3:.0f} ms\n~{missing} missing', ha='center',
                           va='bottom', color=INK, fontsize=8.5)
    pauses_ax.set_ylim(0, top * 1.45)
    pauses_ax.set_ylabel('ms', color=INK_2, fontsize=9.5)
    pauses_ax.grid(axis='y', color=GRID, linewidth=0.8)
    pauses_ax.axvline(0, color=INK, linewidth=1.6)
    pauses_ax.set_xlabel('seconds before the error (0 = the /error message)', color=INK_2, fontsize=9.5)
    pauses_ax.set_title('Pause between boxes, on the camera clock (a spike = boxes missing)', loc='left',
                        color=INK, fontsize=12, pad=10)
    style(pauses_ax)

    # Bottom right: the check, from the same numbers as tools/check_black_box.py.
    every = [x for xs in times.values() for x in xs]
    oldest, newest = -min(every), max(every)
    results = [(newest <= 0, '/error is the newest message'),
               (oldest <= window, f'nothing older than {window:g} s'),
               (oldest >= window - 0.5, f'the full {window:g} s are there\n     (oldest {oldest:.2f} s before)')]
    check.axis('off')
    check.set_title('The check', loc='left', color=INK, fontsize=12, pad=10)
    y = 0.92
    for ok, text in results:
        check.text(0.0, y, 'yes' if ok else 'NO', color=STATUS['OK'] if ok else STATUS['ERROR'], fontsize=10.5,
                   fontweight='bold', va='top', transform=check.transAxes)
        check.text(0.17, y, text, color=INK, fontsize=10.5, va='top', transform=check.transAxes)
        y -= 0.24 if '\n' in text else 0.15
    check.text(0.0, y - 0.06, f'{len(boxes)} boxes, {len(pictures)} pictures,\n{len(health)} statuses, '
               f'{len(times["/error"])} /error', color=INK_2, fontsize=9.5, va='top', transform=check.transAxes)

    fig.savefig(sys.argv[2], dpi=130, facecolor='white', bbox_inches='tight')
    print(f'Picture: {sys.argv[2]}')


if __name__ == '__main__':
    main()
