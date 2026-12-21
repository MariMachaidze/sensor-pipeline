"""Day 3 step 10: the black box's memory. Plain Python, no ROS, so tests can check it with made-up times."""
from collections import deque


class TimeRing:
    """Messages from the last `seconds`, oldest first, and never more than `max_bytes` in all.

    A ring buffer by TIME: a new message goes in at the back, and messages older than `seconds`
    fall out of the front. The byte limit is the safety net (Day 1's drop-oldest queue): if the
    topics send more than planned, the oldest go first, so the ring never grows past its budget.
    """

    def __init__(self, seconds, max_bytes):
        self.window_ns = int(seconds * 1e9)
        self.max_bytes = max_bytes
        self.items = deque()          # (time ns, topic, raw bytes), oldest on the left
        self.bytes = 0
        self.dropped_for_space = 0    # messages that fell out early because of max_bytes

    def push(self, t_ns, topic, data):
        self.items.append((t_ns, topic, data))
        self.bytes += len(data)
        self.forget_before(t_ns - self.window_ns)
        while self.bytes > self.max_bytes:
            self._drop_oldest()
            self.dropped_for_space += 1

    def forget_before(self, t_ns):
        while self.items and self.items[0][0] < t_ns:
            self._drop_oldest()

    def snapshot(self, now_ns):
        """The last `seconds` before now_ns, as a new list. The list holds references to the same
        bytes objects: no message is copied, and the ring can go on changing without touching it."""
        self.forget_before(now_ns - self.window_ns)   # also when nothing new came for a while
        return list(self.items)

    def seconds_held(self):
        return (self.items[-1][0] - self.items[0][0]) / 1e9 if self.items else 0.0

    def _drop_oldest(self):
        _, _, data = self.items.popleft()
        self.bytes -= len(data)


class OnePer:
    """Keeps at most one message per `seconds`. For big topics: one picture per second, not 30."""

    def __init__(self, seconds):
        self.period_ns = int(seconds * 1e9)
        self.next_ns = None           # the earliest time the next one may be kept

    def keep(self, t_ns):
        if self.next_ns is not None and t_ns < self.next_ns:
            return False
        self.next_ns = t_ns + self.period_ns
        return True
