# Our own message type. Sent once per LiDAR scan.
std_msgs/Header header   # when the scan was measured, and by which sensor
bool stop                # true = the robot must stop
float32 distance         # metres to the nearest obstacle in the path (inf = path is empty)
