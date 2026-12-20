"""Day 3 step 8: the health rules. One second of measurements in, OK / WARN / ERROR out.

No ROS and no psutil here, only the decision, so a test can check every rule with made-up numbers.

    ERROR = the robot is blind right now:  the detector isn't running, or no boxes for stale_s seconds.
    WARN  = it still sees, but badly:      too few pictures per second, boxes too old,
                                           or CPU / memory close to the container's limit.
    OK    = none of the above.
"""
from dataclasses import dataclass

OK, WARN, ERROR = 0, 1, 2          # the same numbers ROS's diagnostic_msgs uses
NAMES = ('OK', 'WARN', 'ERROR')


@dataclass
class Limits:
    expected_fps: float = 30.0     # the camera sends 30 pictures per second
    min_fps_share: float = 0.8     # WARN below 80% of that (24 per second)
    max_latency_ms: float = 50.0   # WARN when boxes are older than this (camera -> boxes)
    stale_s: float = 2.0           # ERROR when no boxes arrived for this long
    near_limit: float = 0.95       # WARN when CPU or memory use is above 95% of the limit


@dataclass
class Second:
    """What the monitor measured during the last second."""
    fps: float                     # boxes messages received (one per checked picture)
    latency_ms: float | None       # median camera -> boxes age; None when nothing arrived
    since_last_s: float | None     # seconds since the last boxes; None = no boxes ever yet
    running: bool                  # is the detector process alive?
    cpu_used: float                # CPUs the detector used (1.0 = one core busy the whole second)
    cpu_limit: float               # CPUs the container may use (or the number of cores, no limit)
    ram_mb: float                  # the detector's memory
    ram_limit_mb: float            # the container's memory limit (or the computer's memory)


def judge(s: Second, lim: Limits) -> tuple[int, list[str]]:
    """Returns (level, reasons). Reasons say WHY, so a person can act on the line."""
    errors = []
    if not s.running:
        errors.append('detector not running')
    if s.since_last_s is not None and s.since_last_s >= lim.stale_s:
        errors.append(f'no boxes for {s.since_last_s:.1f} s')
    if errors:
        return ERROR, errors

    warnings = []
    if s.since_last_s is None:
        warnings.append('waiting for the first boxes')
    elif round(s.fps, 1) < lim.min_fps_share * lim.expected_fps:   # decide on the number the line shows
        warnings.append(f'{s.fps:.1f} fps < {lim.min_fps_share * lim.expected_fps:.0f}')
    if s.latency_ms is not None and s.latency_ms > lim.max_latency_ms:
        warnings.append(f'boxes {s.latency_ms:.0f} ms old > {lim.max_latency_ms:.0f}')
    if s.cpu_used >= lim.near_limit * s.cpu_limit:
        warnings.append('CPU at its limit')
    if s.ram_mb >= lim.near_limit * s.ram_limit_mb:
        warnings.append('memory near its limit')
    return (WARN, warnings) if warnings else (OK, [])
