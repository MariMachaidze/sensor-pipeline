# Same program twice, with different settings: one LiDAR, one IMU.
# Both start "unconfigured". Bring them up with: ros2 lifecycle set /lidar_driver configure
from launch import LaunchDescription
from launch_ros.actions import LifecycleNode


def generate_launch_description():
    return LaunchDescription([
        LifecycleNode(package='sensor_drivers', executable='sensor_driver',
                      name='lidar_driver', namespace='', output='screen',
                      parameters=[{'sensor': 'lidar', 'rate_hz': 10.0}]),
        LifecycleNode(package='sensor_drivers', executable='sensor_driver',
                      name='imu_driver', namespace='', output='screen',
                      parameters=[{'sensor': 'imu', 'rate_hz': 100.0}]),
    ])
