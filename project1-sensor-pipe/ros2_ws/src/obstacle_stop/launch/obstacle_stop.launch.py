# Starts the detector and the motor. Try: ros2 launch obstacle_stop obstacle_stop.launch.py go_distance:=2.0
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    names = {'stop_distance': '2.0', 'go_distance': '2.3'}
    return LaunchDescription(
        [DeclareLaunchArgument(name, default_value=value) for name, value in names.items()] + [
            Node(package='obstacle_stop', executable='detector', output='screen',
                 parameters=[{name: ParameterValue(LaunchConfiguration(name), value_type=float)
                              for name in names}],
                 # The detector listens to "points"; connect that to the real LiDAR's topic name.
                 remappings=[('points', '/pandar_xt_32_0_lidar')]),
            Node(package='obstacle_stop', executable='motor', output='screen'),
        ])
