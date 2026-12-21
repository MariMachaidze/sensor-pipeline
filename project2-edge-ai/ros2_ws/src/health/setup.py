from setuptools import find_packages, setup

package_name = 'health'

setup(
    name=package_name,
    version='0.1.0',
    packages=find_packages(exclude=['test']),
    data_files=[
        ('share/ament_index/resource_index/packages', ['resource/' + package_name]),   # "this package exists"
        ('share/' + package_name, ['package.xml']),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    maintainer='todo',
    maintainer_email='todo@example.com',
    description='Day 3 steps 8 and 10: health monitor and black box',
    license='MIT',
    entry_points={'console_scripts': ['health_monitor = health.monitor:main',     # ros2 run health health_monitor
                                      'black_box = health.black_box:main']},         # ros2 run health black_box
)
