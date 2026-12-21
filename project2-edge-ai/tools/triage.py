#!/usr/bin/env python3
"""Day 3 step 11: triage report. Reads a bag and lists what is wrong in it, topic by topic.

Each kind of problem leaves its own fingerprint on step 9's two clocks
(recorded = when the recorder got the message, stamp = when the sensor made it):
  MISSING      a pause on the sensor clock: messages were never made, or were lost on the way
  STOPPED      a topic goes silent long before the bag ends (STARTED LATE: long after it starts)
  LATE         recorded - stamp jumps above its usual value for a while: held up, nothing lost
  CLOCK AHEAD  recorded - stamp is below zero: the sensor's clock is ahead of the computer's
"Usual" = the topic's own median, so each topic is judged against itself.

--baseline FINDINGS.json  findings from an earlier run on the original bag: a finding that is there
                          too is marked "already in the original"
--key KEY.json            the answer key from tools/plant_problems.py. It is opened only AFTER the
                          search, to grade it: did the search find every planted problem?
--signals OUT.csv         every message's two times, for the picture (tools/plot_triage.py)

Usage (edge-ros container, ROS sourced):
    python3 tools/triage.py BAG [--json OUT.json] [--baseline FINDINGS.json] [--key KEY.json] [--signals OUT.csv]
"""
import argparse
import csv
import json
import statistics

GAP_FACTOR = 1.5      # step 9's rule: a pause longer than 1.5 x the usual pause
LATE_S = 0.050        # recorded more than 50 ms later than usual = late
AHEAD_S = 0.005       # stamps more than 5 ms ahead of the recorder = clock ahead
SILENT_MIN_S = 0.5    # silent for 0.5 s (or 3 usual pauses, if that is longer) at the start or the end
MATCH_S = 0.3         # grading: a finding within 0.3 s of a planted problem found it

MEANING = {
    'missing': 'a sensor or its link dropped data: cable, USB or network bandwidth, overloaded driver',
    'stopped': 'the driver crashed or the device disconnected (a health monitor should say ERROR)',
    'started_late': 'the driver started late, or the recorder subscribed late',
    'late': 'delivery was held up (busy CPU, full network, slow disk); the data is all there',
    'clock_ahead': 'time sync (PTP/NTP) is broken: fusing this sensor with others will mismatch in time',
}


# ---- The search: plain Python on lists of times (seconds after the bag starts), no ROS ----

def finding(kind, topic, start, end, text):
    return dict(kind=kind, topic=topic, start=round(start, 3), end=round(end, 3), text=text)


def missing(topic, times, stamps):
    """Pauses on the sensor clock (the recorded clock if the message has no stamp). A missing message
    has no recorded time, so 'when' = the pause on the sensor clock + the topic's usual delay
    (recorded - stamp): when the missing messages would have been recorded."""
    clock = stamps or times
    if len(clock) < 3:
        return []
    shift = statistics.median(t - s for t, s in zip(times, stamps)) if stamps else 0.0
    pauses = [b - a for a, b in zip(clock, clock[1:])]
    usual = statistics.median(pauses)
    found = []
    for i, pause in enumerate(pauses):
        if pause > GAP_FACTOR * usual:
            n = round(pause / usual) - 1
            found.append(finding('missing', topic, clock[i] + shift, clock[i + 1] + shift,
                                 f'~{n} missing: a {pause * 1e3:.0f} ms pause on the '
                                 f'{"sensor" if stamps else "recorded"} clock (usual {usual * 1e3:.0f} ms)'))
    return found


def silent_edges(topic, times, duration):
    """Silent for a long time at the start or the end of the bag."""
    if len(times) < 3:
        return []
    usual = statistics.median(b - a for a, b in zip(times, times[1:]))
    limit = max(3 * usual, SILENT_MIN_S)
    found = []
    if times[0] > limit:
        found.append(finding('started_late', topic, 0.0, times[0], f'nothing until {times[0]:.2f} s'))
    if duration - times[-1] > limit:
        found.append(finding('stopped', topic, times[-1], duration,
                             f'last message at {times[-1]:.2f} s, then silent for {duration - times[-1]:.2f} s '
                             f'(usual pause {usual * 1e3:.0f} ms)'))
    return found


def late(topic, times, stamps):
    """Stretches where recorded - stamp is more than LATE_S above the topic's usual value."""
    if len(stamps) < 3:
        return []
    delays = [t - s for t, s in zip(times, stamps)]
    usual = statistics.median(delays)
    episodes, current = [], None                        # current: [first, last, count, worst]
    for t, d in zip(times, delays):
        if d - usual > LATE_S:
            if current is None:
                current = [t, t, 0, 0.0]
            current[1], current[2], current[3] = t, current[2] + 1, max(current[3], d - usual)
        elif current:
            episodes.append(current)
            current = None
    if current:
        episodes.append(current)
    return [finding('late', topic, first, last, f'{n} messages up to {worst * 1e3:.0f} ms later than usual '
                    f'(usually recorded {usual * 1e3:.0f} ms after the stamp)')
            for first, last, n, worst in episodes]


def clock_ahead(topic, times, stamps):
    """Recorded BEFORE it was made? Then the sensor's clock is ahead of the recorder's."""
    if len(stamps) < 3:
        return []
    usual = statistics.median(t - s for t, s in zip(times, stamps))
    if usual >= -AHEAD_S:
        return []
    return [finding('clock_ahead', topic, times[0], times[-1],
                    f'stamps {-usual * 1e3:.0f} ms ahead of the recorder: recorded before it was made?')]


def search(topics, duration):
    """topics: {name: (recorded times, stamps)}, seconds after the bag starts. All findings, by time."""
    found = []
    for name, (times, stamps) in topics.items():
        found += missing(name, times, stamps) + silent_edges(name, times, duration)
        found += late(name, times, stamps) + clock_ahead(name, times, stamps)
    return sorted(found, key=lambda f: (f['start'], f['kind'], f['topic']))


def same(a, b):
    return a['kind'] == b['kind'] and a['topic'] == b['topic'] and abs(a['start'] - b['start']) <= MATCH_S


def grade(found, key, baseline):
    """Which planted problems were found, and what else was found: already in the original, or a false alarm."""
    hits, used = [], set()
    for planted in key:
        hit = next((i for i, f in enumerate(found) if i not in used and f['kind'] == planted['kind']
                    and f['topic'] == planted['topic'] and f['start'] <= planted['end'] + MATCH_S
                    and f['end'] >= planted['start'] - MATCH_S), None)
        hits.append((planted, hit))
        if hit is not None:
            used.add(hit)
    others = [i for i in range(len(found)) if i not in used]
    already = [i for i in others if any(same(found[i], b) for b in baseline)]
    false_alarms = [i for i in others if i not in already]
    return hits, already, false_alarms


# ---- Reading the bag and printing the report (needs ROS) ----

def read(uri):
    from bag_report import read_bag                     # step 9: every message's two clocks
    info, topics, _, read_s = read_bag(uri)
    start = info.starting_time.nanoseconds * 1e-9
    return ({name: ([t - start for t in topic['times']], [s - start for s in topic['stamps']])
             for name, topic in topics.items()}, info.duration.nanoseconds * 1e-9, info.message_count, read_s)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('bag')
    parser.add_argument('--json')
    parser.add_argument('--baseline')
    parser.add_argument('--key')
    parser.add_argument('--signals')
    args = parser.parse_args()

    topics, duration, count, read_s = read(args.bag)
    found = search(topics, duration)                    # the search: only the bag, nothing else
    baseline = json.load(open(args.baseline)) if args.baseline else []
    if args.json:
        with open(args.json, 'w') as f:
            json.dump(found, f, indent=1)
    if args.signals:
        with open(args.signals, 'w', newline='') as f:
            out = csv.writer(f)
            out.writerow(['topic', 'recorded_s', 'stamp_s'])
            for name, (times, stamps) in sorted(topics.items()):
                out.writerows([name, f'{t:.4f}', f'{s:.4f}' if stamps else ''] for t, s in
                              zip(times, stamps or [None] * len(times)))

    print(f'TRIAGE {args.bag} | {len(topics)} topics, {duration:.2f} s, {count} messages | read in {read_s:.1f} s')
    print(f'  {"#":>2}  {"kind":<12} {"topic":<29} {"when (s)":<11} what')
    for n, f in enumerate(found, 1):
        old = '  (already in the original)' if any(same(f, b) for b in baseline) else ''
        print(f'  {n:>2}  {f["kind"].upper().replace("_", " "):<12} {f["topic"]:<29} '
              f'{f["start"]:4.2f}-{f["end"]:<6.2f} {f["text"]}{old}')
    print(f'  {len(found)} findings. What each kind usually means:')
    for kind in dict.fromkeys(f['kind'] for f in found):
        print(f'    {kind.upper().replace("_", " "):<12} {MEANING[kind]}')

    if not args.key:
        return
    key = json.load(open(args.key))                     # the answer key: opened only now
    hits, already, false_alarms = grade(found, key, baseline)
    print(f'\nGRADING against the answer key {args.key}')
    for planted, hit in hits:
        result = f'FOUND as #{hit + 1}' if hit is not None else 'MISSED'
        print(f'  {result:<12} {planted["kind"]:<12} {planted["topic"]:<24} planted {planted["start"]:.2f}-'
              f'{planted["end"]:.2f} s: {planted["story"]}')
    print(f'  the other {len(already) + len(false_alarms)}: {len(already)} already in the original bag, '
          f'{len(false_alarms)} false alarm(s){" " + str([i + 1 for i in false_alarms]) if false_alarms else ""}')
    n_found = sum(hit is not None for _, hit in hits)
    print(f'CHECK finds every planted problem: {"yes" if n_found == len(key) else "NO"} ({n_found} of {len(key)}) | '
          f'false alarms: {len(false_alarms)}')


if __name__ == '__main__':
    main()
