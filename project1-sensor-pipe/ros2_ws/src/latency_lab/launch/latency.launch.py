# Day 2 step 10: one source and one sink, run in one of three ways.
#   mode:=processes  two separate programs               (pack -> DDS -> unpack)
#   mode:=together   one program, intra-process OFF      (still pack -> DDS -> unpack)
#   mode:=zerocopy   one program, intra-process ON       (only a pointer is passed)
# Example: ros2 launch latency_lab latency.launch.py mode:=zerocopy size_bytes:=4194304
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction, Shutdown
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import ComposableNodeContainer, Node
from launch_ros.descriptions import ComposableNode

MODES = ('processes', 'together', 'zerocopy')


def make_nodes(context):
    mode = LaunchConfiguration('mode').perform(context)
    if mode not in MODES:
        raise RuntimeError(f'mode must be one of {MODES}, not "{mode}"')
    count = int(LaunchConfiguration('count').perform(context))
    source_params = [{'size_bytes': int(LaunchConfiguration('size_bytes').perform(context)),
                      'count': count}]
    sink_params = [{'count': count, 'mode': mode, 'csv': LaunchConfiguration('csv').perform(context)}]

    if mode == 'processes':
        # Two programs. When the sink finishes, Shutdown() stops the whole launch (and the source).
        return [Node(package='latency_lab', executable='source', parameters=source_params, output='screen'),
                Node(package='latency_lab', executable='sink', parameters=sink_params, output='screen',
                     on_exit=Shutdown())]

    # One program (the container) holding both components. The only difference between
    # "together" and "zerocopy" is this one switch.
    ipc = [{'use_intra_process_comms': mode == 'zerocopy'}]
    return [ComposableNodeContainer(
        name='pipeline', namespace='', package='rclcpp_components', executable='component_container',
        composable_node_descriptions=[
            ComposableNode(package='latency_lab', plugin='latency_lab::Source',
                           parameters=source_params, extra_arguments=ipc),
            ComposableNode(package='latency_lab', plugin='latency_lab::Sink',
                           parameters=sink_params, extra_arguments=ipc),
        ],
        output='screen', on_exit=Shutdown())]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('mode', default_value='zerocopy', description=' | '.join(MODES)),
        DeclareLaunchArgument('size_bytes', default_value='1024'),
        DeclareLaunchArgument('count', default_value='100'),
        DeclareLaunchArgument('csv', default_value='', description='file for every single delay'),
        OpaqueFunction(function=make_nodes),
    ])
