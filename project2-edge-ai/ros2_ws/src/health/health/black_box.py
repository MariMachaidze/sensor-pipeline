"""Day 3 step 10: the black box. It keeps the last 30 s of the robot's topics in memory, and saves
them as a bag when anything publishes on /error.

Like a plane's flight recorder: it records all the time, but only the last part is kept. Nothing
touches the disk until an error, so it never fills the disk and costs no disk writes.

What it keeps (every picture would be 30 s x 30 per second x 6.9 MB = 6.2 GB: far too much):
  /detections, /diagnostics, /error   every message (they are small)
  /camera/image_raw                   at most one picture per second
Never more than max_mb (400 MB) in all: if more comes, the oldest goes first.

rosbag2 has a "snapshot mode" too (ros2 bag record --snapshot-mode), but in Jazzy it keeps a number
of BYTES (--max-cache-size), not seconds, and it saves on a service call, not on a topic.

Usage: ros2 run health black_box --ros-args -p out:=/bags
"""
import datetime
import os
import resource
import threading
import time

import rclpy
import rosbag2_py
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
from rclpy.qos import QoSProfile, qos_profile_sensor_data
from rclpy.serialization import deserialize_message
from rosidl_runtime_py.utilities import get_message
from std_msgs.msg import String

from health.ring import OnePer, TimeRing

# topic: (message type, keep at most one message per N seconds; 0 = keep every message)
TOPICS = {
    '/camera/image_raw': ('sensor_msgs/msg/Image', 1.0),
    '/detections': ('vision_msgs/msg/Detection2DArray', 0),
    '/diagnostics': ('diagnostic_msgs/msg/DiagnosticArray', 0),
    '/error': ('std_msgs/msg/String', 0),
}


def memory_peak_mb():
    """The most memory this program has held so far (Linux counts it in KB)."""
    return resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1000


class BlackBox(Node):
    def __init__(self):
        super().__init__('black_box')
        self.seconds = self.declare_parameter('seconds', 30.0).value
        max_mb = self.declare_parameter('max_mb', 400).value
        self.out = self.declare_parameter('out', '/bags').value
        self.ring = TimeRing(self.seconds, int(max_mb * 1e6))    # MB = 1,000,000 bytes, as in step 9
        self.saving = False
        self.started = time.monotonic()

        for topic, (type_name, one_per_s) in TOPICS.items():
            thin = OnePer(one_per_s) if one_per_s else None
            # The camera sends "best effort" (sensor data QoS); a "reliable" listener would not connect.
            qos = qos_profile_sensor_data if type_name.endswith('Image') else QoSProfile(depth=100)
            # raw=True: the message stays as the bytes that came over the wire. No unpacking, and a
            # bag stores exactly those bytes anyway.
            self.create_subscription(get_message(type_name), topic,
                                     lambda data, topic=topic, thin=thin: self.on_message(topic, thin, data),
                                     qos, raw=True)
        self.create_timer(5.0, self.status)

    def on_message(self, topic, thin, data):
        now = self.get_clock().now().nanoseconds
        if thin and not thin.keep(now):
            return                                   # one of the 29 pictures a second we skip
        self.ring.push(now, topic, data)
        if topic == '/error':
            self.on_error(now, deserialize_message(data, String).data)

    def on_error(self, now, reason):
        if self.saving:
            print(f'BLACKBOX another error while saving the last one: skipped ("{reason}")', flush=True)
            return
        messages = self.ring.snapshot(now)           # the last 30 s, /error included; no bytes copied
        self.saving = True
        # Writing ~200 MB takes a while. A second thread does it, so this one keeps listening.
        threading.Thread(target=self.save, args=(messages, now, reason)).start()

    def save(self, messages, error_ns, reason):
        started = time.monotonic()
        uri = os.path.join(self.out, 'blackbox_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
        writer = rosbag2_py.SequentialWriter()
        writer.open(rosbag2_py.StorageOptions(uri=uri, storage_id='mcap'),
                    rosbag2_py.ConverterOptions('cdr', 'cdr'))
        for i, topic in enumerate(sorted({topic for _, topic, _ in messages})):
            writer.create_topic(rosbag2_py.TopicMetadata(i, topic, TOPICS[topic][0], 'cdr'))
        for t_ns, topic, data in messages:
            writer.write(topic, data, t_ns)          # the time it arrived here = its recorded time
        writer.close()                               # writes the MCAP index and metadata.yaml
        size_mb = sum(len(data) for _, _, data in messages) / 1e6
        print(f'BLACKBOX saved {len(messages)} messages, {size_mb:.0f} MB, from '
              f'{(error_ns - messages[0][0]) / 1e9:.1f} s before the error "{reason}" '
              f'in {time.monotonic() - started:.1f} s -> {uri}', flush=True)
        self.saving = False

    def status(self):
        ring = self.ring
        pictures = sum(1 for _, topic, _ in ring.items if topic == '/camera/image_raw')
        print(f'BLACKBOX {time.monotonic() - self.started:3.0f} s | holding the last {ring.seconds_held():4.1f} s '
              f'of {self.seconds:g} | {len(ring.items):4d} messages, {pictures:2d} pictures | '
              f'{ring.bytes / 1e6:3.0f} MB of {ring.max_bytes / 1e6:.0f} | '
              f'dropped for space {ring.dropped_for_space} | memory peak {memory_peak_mb():.0f} MB', flush=True)


def main():
    rclpy.init()
    node = BlackBox()
    try:
        rclpy.spin(node)
    except (KeyboardInterrupt, ExternalShutdownException):   # Ctrl+C or timeout's SIGINT
        pass
    finally:
        node.destroy_node()
        rclpy.try_shutdown()


if __name__ == '__main__':
    main()
