"""Day 3 step 8: the health monitor. ONE status line per second about the detector.

It watches the detector from the OUTSIDE, without changing a line of the detector:
  - fps and latency: it listens to the detector's boxes (/detections). Every boxes message carries
    the PICTURE's camera time stamp, so  now - stamp = how old the boxes are (camera -> boxes).
  - CPU and memory: psutil reads the detector process's numbers from /proc, where Linux keeps them.
  - the budget: the container's limits from /sys/fs/cgroup (step 7). So it runs in the detector's
    container, and shares its budget.
The same status also goes to /diagnostics, ROS's standard health topic (Foxglove and rqt show it).
Step 10: when the status turns ERROR, it says so ONCE on /error. The black box saves on that.

Usage: ros2 run health health_monitor --ros-args -p csv:=/results/step8/health.csv
"""
import csv
import socket
import statistics
import time

import psutil
import rclpy
from diagnostic_msgs.msg import DiagnosticArray, DiagnosticStatus, KeyValue
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
from rclpy.time import Time
from std_msgs.msg import String
from vision_msgs.msg import Detection2DArray

from health.rules import ERROR, NAMES, OK, Limits, Second, judge


def cpu_limit():
    """CPUs the container may use: --cpus=2 makes the kernel write '200000 100000' (step 7).
    No limit: every core counts."""
    try:
        with open('/sys/fs/cgroup/cpu.max') as f:
            quota, period = f.read().split()
        if quota != 'max':
            return int(quota) / int(period)
    except (OSError, ValueError):
        pass
    return float(psutil.cpu_count())


def memory_limit_mb():
    """The container's memory limit (--memory=2g -> 2147483648 bytes). No limit: the computer's memory."""
    try:
        with open('/sys/fs/cgroup/memory.max') as f:
            value = f.read().strip()
        if value != 'max':
            return int(value) / 2**20
    except (OSError, ValueError):
        pass
    return psutil.virtual_memory().total / 2**20


class HealthMonitor(Node):
    def __init__(self):
        super().__init__('health_monitor')
        self.process_name = self.declare_parameter('process_name', 'detector_node').value
        self.limits = Limits(expected_fps=self.declare_parameter('expected_fps', 30.0).value,
                             max_latency_ms=self.declare_parameter('max_latency_ms', 50.0).value,
                             stale_s=self.declare_parameter('stale_s', 2.0).value)
        csv_path = self.declare_parameter('csv', '').value

        self.ages_ms = []             # camera -> boxes age of every boxes message this second
        self.last_boxes = None        # when the last boxes arrived; None = none yet
        self.detector = None          # the detector process (psutil), found by its name
        self.me = psutil.Process()    # the monitor itself: it must stay cheap
        self.me.cpu_percent()         # psutil counts CPU between two calls: this first call starts it
        self.started = self.last_report = time.monotonic()
        self.seconds = [0, 0, 0]      # how many seconds were OK / WARN / ERROR
        self.my_cpu = []
        self.csv_file = open(csv_path, 'w', newline='') if csv_path else None
        if self.csv_file:
            self.csv = csv.writer(self.csv_file)
            self.csv.writerow(['t_s', 'level', 'fps', 'latency_ms', 'worst_ms', 'since_last_s', 'running',
                               'cpu_used', 'cpu_limit', 'ram_mb', 'ram_limit_mb', 'monitor_cpu', 'reasons'])

        self.create_subscription(Detection2DArray, 'detections', self.on_boxes, 10)
        self.diagnostics = self.create_publisher(DiagnosticArray, '/diagnostics', 10)
        self.errors = self.create_publisher(String, '/error', 10)
        self.last_level = OK
        self.create_timer(1.0, self.report)
        # Both callbacks run in ONE thread (rclpy.spin), one after the other: no locks needed.

    def on_boxes(self, msg):
        # Same computer, same clock: now - the picture's camera stamp = the age of these boxes.
        age = self.get_clock().now() - Time.from_msg(msg.header.stamp)
        self.ages_ms.append(age.nanoseconds / 1e6)
        self.last_boxes = time.monotonic()

    def find_detector(self):
        """The detector process, or None. Looked up again by name if it died (or restarted)."""
        try:
            if self.detector and self.detector.status() != psutil.STATUS_ZOMBIE:
                return self.detector
        except psutil.NoSuchProcess:
            pass
        self.detector = None
        for p in psutil.process_iter(['name', 'status']):
            if p.info['name'] == self.process_name and p.info['status'] != psutil.STATUS_ZOMBIE:
                self.detector = p
                p.cpu_percent()       # start its CPU count; the first real number comes next second
                break
        return self.detector

    def report(self):
        now = time.monotonic()
        elapsed, self.last_report = now - self.last_report, now
        ages, self.ages_ms = self.ages_ms, []

        cpu_used = ram_mb = 0.0
        detector = self.find_detector()
        if detector:
            try:
                with detector.oneshot():                           # read /proc once for both numbers
                    cpu_used = detector.cpu_percent() / 100        # 100% = one core busy all second
                    ram_mb = detector.memory_info().rss / 2**20    # memory it holds right now
            except psutil.NoSuchProcess:                           # died between the two lines
                detector = self.detector = None

        second = Second(fps=len(ages) / elapsed,
                        latency_ms=statistics.median(ages) if ages else None,
                        since_last_s=None if self.last_boxes is None else now - self.last_boxes,
                        running=detector is not None, cpu_used=cpu_used, cpu_limit=cpu_limit(),
                        ram_mb=ram_mb, ram_limit_mb=memory_limit_mb())
        level, reasons = judge(second, self.limits)
        self.seconds[level] += 1
        my_cpu = self.me.cpu_percent() / 100
        self.my_cpu.append(my_cpu)

        # The one line. Same columns every second, so a person can read down a column.
        boxes = f'boxes {second.latency_ms:3.0f} ms old (worst {max(ages):3.0f})' if ages else 'no boxes' + ' ' * 18
        line = (f'HEALTH {NAMES[level]:<5} {now - self.started:3.0f} s | {second.fps:4.1f} fps | {boxes} | '
                f'detector CPU {cpu_used:4.2f} of {second.cpu_limit:g}, RAM {ram_mb:3.0f} of {second.ram_limit_mb:.0f} MB'
                f' | monitor CPU {my_cpu:.3f}')
        print(line + (' | ' + '; '.join(reasons) if reasons else ''), flush=True)

        if self.csv_file:
            self.csv.writerow([f'{now - self.started:.1f}', NAMES[level], f'{second.fps:.1f}',
                               f'{second.latency_ms:.1f}' if ages else '', f'{max(ages):.1f}' if ages else '',
                               '' if second.since_last_s is None else f'{second.since_last_s:.2f}',
                               int(second.running), f'{cpu_used:.3f}', f'{second.cpu_limit:g}',
                               f'{ram_mb:.0f}', f'{second.ram_limit_mb:.0f}', f'{my_cpu:.3f}', '; '.join(reasons)])
            self.csv_file.flush()

        # The ROS way: the same status on /diagnostics, for any tool on the robot to show or record.
        status = DiagnosticStatus(level=bytes([level]), name='detector', hardware_id=socket.gethostname(),
                                  message='; '.join(reasons) or 'OK',
                                  values=[KeyValue(key='fps', value=f'{second.fps:.1f}'),
                                          KeyValue(key='latency_ms', value=f'{second.latency_ms or 0:.0f}'),
                                          KeyValue(key='cpu_used', value=f'{cpu_used:.2f}'),
                                          KeyValue(key='ram_mb', value=f'{ram_mb:.0f}')])
        array = DiagnosticArray(status=[status])
        array.header.stamp = self.get_clock().now().to_msg()
        self.diagnostics.publish(array)

        # Step 10: /error only when the status TURNS to ERROR, not every second it stays there:
        # one error = one black box bag. (After /diagnostics, so the bag gets this last status too.)
        if level == ERROR and self.last_level != ERROR:
            self.errors.publish(String(data='detector: ' + '; '.join(reasons)))
            print(f'HEALTH sent /error: detector: {"; ".join(reasons)}', flush=True)
        self.last_level = level

    def summary(self):
        total = sum(self.seconds)
        mean_cpu = statistics.mean(self.my_cpu) if self.my_cpu else 0
        print(f'SUMMARY {total} status lines in {time.monotonic() - self.started:.0f} s | '
              f'OK {self.seconds[0]}, WARN {self.seconds[1]}, ERROR {self.seconds[2]} | '
              f'monitor CPU {mean_cpu:.3f} on average', flush=True)
        if self.csv_file:
            self.csv_file.close()


def main():
    rclpy.init()
    node = HealthMonitor()
    try:
        rclpy.spin(node)
    except (KeyboardInterrupt, ExternalShutdownException):   # Ctrl+C or timeout's SIGINT
        pass
    finally:
        node.summary()
        node.destroy_node()
        rclpy.try_shutdown()


if __name__ == '__main__':
    main()
