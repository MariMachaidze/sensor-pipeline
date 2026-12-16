# Starts both programs with one command: ros2 launch hello_robot hello.launch.py
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(package='hello_robot', executable='talker', output='screen'),
        Node(package='hello_robot', executable='listener', output='screen'),
    ])
