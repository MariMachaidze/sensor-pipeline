#!/usr/bin/env python3
"""Draws the robot, its frames and a point the camera sees, as frames.svg (top view + side view).

Usage: ros2 run robot_frames draw_frames --ros-args -p x:=0.0 -p y:=0.0 -p z:=2.0
"""
import numpy as np
import rclpy
from rclpy.duration import Duration
from rclpy.time import Time
import tf2_ros

FRAMES = ['base_link', 'PandarXT-32_0', 'D455_1']
AXIS_COLORS = ['#d62728', '#2ca02c', '#1f77b4']   # x red, y green, z blue (the usual rule)
SCALE = 200                                        # pixels per metre
X_RANGE = (-0.6, 2.7)


def rotation_matrix(q):
    x, y, z, w = q.x, q.y, q.z, q.w
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def panel(title, top, up_range, up_axis, frames, point, label):
    """One view. Robot's x goes right; up_axis (1 = y for the top view, 2 = z for the side view) goes up."""
    width = (X_RANGE[1] - X_RANGE[0]) * SCALE
    height = (up_range[1] - up_range[0]) * SCALE

    def px(p):   # metres -> pixels
        return (X_RANGE[0] * -SCALE + p[0] * SCALE + 20, top + 30 + (up_range[1] - p[up_axis]) * SCALE)

    out = [f'<text x="20" y="{top + 20}" font-size="16" font-weight="bold">{title}</text>',
           f'<rect x="20" y="{top + 30}" width="{width:.0f}" height="{height:.0f}" fill="#fafafa" stroke="#ccc"/>']
    # The body: a box from x -0.4 to 0.3, y -0.25 to 0.25, z 0.05 to 0.35 (as in the URDF).
    low, high = (np.array([-0.4, -0.25, 0.05]), np.array([0.3, 0.25, 0.35]))
    (x1, y1), (x2, y2) = px(np.array([low[0], 0, 0]) + np.eye(3)[up_axis] * high[up_axis]), px(
        np.array([high[0], 0, 0]) + np.eye(3)[up_axis] * low[up_axis])
    out.append(f'<rect x="{x1:.1f}" y="{y1:.1f}" width="{x2 - x1:.1f}" height="{y2 - y1:.1f}" '
               f'fill="#e8e8e8" stroke="#888"/>')
    if up_axis == 2:   # the floor, as measured in step 5 (0.54 m below the LiDAR)
        fx, fy = px(np.array([0, 0, -0.05]))
        out.append(f'<line x1="20" y1="{fy:.1f}" x2="{width + 20:.0f}" y2="{fy:.1f}" stroke="#999" '
                   f'stroke-dasharray="4"/><text x="{width - 20:.0f}" y="{fy - 4:.1f}" font-size="11" '
                   f'fill="#999">floor</text>')
    labels = []   # where the names already are, so they don't overlap
    for name, (origin, rot) in frames.items():
        ox, oy = px(origin)
        for i in range(3):   # the frame's own x, y and z, drawn 0.2 m long
            ex, ey = px(origin + rot[:, i] * 0.2)
            if abs(ex - ox) + abs(ey - oy) > 2:
                out.append(f'<line x1="{ox:.1f}" y1="{oy:.1f}" x2="{ex:.1f}" y2="{ey:.1f}" '
                           f'stroke="{AXIS_COLORS[i]}" stroke-width="3"/>')
        lx, ly = ox + 6, oy - 6
        while any(abs(lx - x) < 60 and abs(ly - y) < 14 for x, y in labels):
            ly += 16   # same spot as another frame (e.g. LiDAR above base_link): write it lower
        labels.append((lx, ly))
        out.append(f'<circle cx="{ox:.1f}" cy="{oy:.1f}" r="3"/>'
                   f'<text x="{lx:.1f}" y="{ly:.1f}" font-size="12">{name}</text>')
    cx, cy = px(frames['D455_1'][0])
    tx, ty = px(point)
    out.append(f'<line x1="{cx:.1f}" y1="{cy:.1f}" x2="{tx:.1f}" y2="{ty:.1f}" stroke="#ff7f0e" '
               f'stroke-dasharray="5"/><circle cx="{tx:.1f}" cy="{ty:.1f}" r="6" fill="#ff7f0e"/>'
               f'<text x="{tx - 120:.1f}" y="{ty - 12:.1f}" font-size="12">{label}</text>')
    return out, top + 30 + height


def main():
    rclpy.init()
    node = rclpy.create_node('draw_frames')
    seen = np.array([node.declare_parameter(k, v).value for k, v in (('x', 0.0), ('y', 0.0), ('z', 2.0))])
    buffer = tf2_ros.Buffer()
    tf2_ros.TransformListener(buffer, node)

    frames = {}
    give_up = node.get_clock().now() + Duration(seconds=10)
    for name in FRAMES:   # where is each frame, seen from base_link?
        while not buffer.can_transform('base_link', name, Time()):
            rclpy.spin_once(node, timeout_sec=0.1)   # let the listener receive /tf_static
            if node.get_clock().now() > give_up:
                print(f"can't find frame {name}. Is robot.launch.py running?")
                return
        t = buffer.lookup_transform('base_link', name, Time()).transform
        frames[name] = (np.array([t.translation.x, t.translation.y, t.translation.z]), rotation_matrix(t.rotation))

    origin, rot = frames['D455_1']
    point = origin + rot @ seen   # the same conversion tf2 does: turn it, then move it
    label = f'({point[0]:.2f}, {point[1]:.2f}, {point[2]:.2f}) in base_link'

    svg, bottom = panel('Top view (looking down; forward is right, left is up)', 0, (-0.6, 0.6), 1,
                        frames, point, label)
    side, bottom = panel('Side view (from the left; forward is right, up is up)', bottom + 20, (-0.1, 0.8), 2,
                         frames, point, label)
    legend = (f'<text x="20" y="{bottom + 24}" font-size="13">Arrows: <tspan fill="{AXIS_COLORS[0]}">x</tspan> '
              f'<tspan fill="{AXIS_COLORS[1]}">y</tspan> <tspan fill="{AXIS_COLORS[2]}">z</tspan> of each frame. '
              f'Orange: the point the camera sees at ({seen[0]}, {seen[1]}, {seen[2]}) in D455_1.</text>')
    width = (X_RANGE[1] - X_RANGE[0]) * SCALE + 40
    with open('frames.svg', 'w') as f:
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{width:.0f}" height="{bottom + 40:.0f}" '
                f'font-family="sans-serif">\n<rect width="100%" height="100%" fill="white"/>\n')
        f.write('\n'.join(svg + side + [legend]))
        f.write('\n</svg>\n')
    print(f'camera point -> base_link: {label}\nwrote frames.svg')
    rclpy.shutdown()


if __name__ == '__main__':
    main()
