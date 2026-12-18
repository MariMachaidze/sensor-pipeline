# Publishes the robot's frames from the URDF: ros2 launch robot_frames robot.launch.py
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    urdf_file = os.path.join(get_package_share_directory('robot_frames'), 'urdf', 'robot.urdf')
    with open(urdf_file) as f:
        robot_description = f.read()
    return LaunchDescription([
        # Reads the URDF and announces where every part is, on the /tf_static topic.
        Node(package='robot_state_publisher', executable='robot_state_publisher', output='screen',
             parameters=[{'robot_description': robot_description}]),
    ])
