// Step 9's check: convert known points and get known answers.
#include <gtest/gtest.h>

#include <cmath>

#include "geometry_msgs/msg/point_stamped.hpp"
#include "geometry_msgs/msg/transform_stamped.hpp"
#include "tf2/LinearMath/Quaternion.h"
#include "tf2/buffer_core.h"
#include "tf2_geometry_msgs/tf2_geometry_msgs.hpp"

using geometry_msgs::msg::PointStamped;
using geometry_msgs::msg::TransformStamped;

namespace {
// "child sits at (x, y, z) in parent, turned by roll, pitch, yaw" -- the same numbers as in the URDF.
TransformStamped mount(const char* parent, const char* child, double x, double y, double z,
                       double roll, double pitch, double yaw) {
    TransformStamped t;
    t.header.frame_id = parent;
    t.child_frame_id = child;
    t.transform.translation.x = x;
    t.transform.translation.y = y;
    t.transform.translation.z = z;
    tf2::Quaternion q;
    q.setRPY(roll, pitch, yaw);
    t.transform.rotation = tf2::toMsg(q);
    return t;
}

PointStamped point(double x, double y, double z) {
    PointStamped p;
    p.point.x = x;
    p.point.y = y;
    p.point.z = z;
    return p;
}

constexpr double kQuarter = M_PI / 2;   // 90 degrees
// A perfectly mounted camera: 0.332 m forward, 0.083 m left, 0.327 m up, camera rule (z forward).
const TransformStamped kIdealCamera = mount("base_link", "D455_1", 0.332, 0.083, 0.327, -kQuarter, 0, -kQuarter);
}  // namespace

TEST(CameraToBase, StraightAheadOfTheCamera) {
    PointStamped out;
    tf2::doTransform(point(0, 0, 2), out, kIdealCamera);   // 2 m along the camera's z (forward)
    EXPECT_NEAR(out.point.x, 2.332, 1e-9);                 // 2 m + the camera's 0.332 m
    EXPECT_NEAR(out.point.y, 0.083, 1e-9);
    EXPECT_NEAR(out.point.z, 0.327, 1e-9);
}

TEST(CameraToBase, RightAndDownInTheCameraAreRightAndDownForTheRobot) {
    PointStamped out;
    tf2::doTransform(point(0.5, 0.3, 2), out, kIdealCamera);   // camera: x right, y down
    EXPECT_NEAR(out.point.x, 2.332, 1e-9);
    EXPECT_NEAR(out.point.y, 0.083 - 0.5, 1e-9);   // robot: y is LEFT, so right is minus
    EXPECT_NEAR(out.point.z, 0.327 - 0.3, 1e-9);   // robot: z is UP, so down is minus
}

TEST(CameraToBase, TheRealCameraIsTiltedALittle) {
    // The numbers from the URDF (measured on the real robot): about 1.2 degrees off.
    const auto real = mount("base_link", "D455_1", 0.33247, 0.08261, 0.32661, -1.54923, -0.00145, -1.57308);
    PointStamped out;
    tf2::doTransform(point(0, 0, 2), out, real);
    EXPECT_NEAR(out.point.x, 2.332, 0.001);
    EXPECT_NEAR(out.point.y, 0.078, 0.001);
    EXPECT_NEAR(out.point.z, 0.370, 0.001);   // 4 cm higher than the ideal camera says
}

TEST(FrameTree, CameraToLidarGoesThroughBaseLink) {
    tf2::BufferCore tree;
    tree.setTransform(kIdealCamera, "test", true);   // true = static: it never moves
    tree.setTransform(mount("base_link", "PandarXT-32_0", 0, 0, 0.493, 0, 0, 0), "test", true);

    // Nobody told the tree camera -> lidar directly. It finds the way via base_link.
    const auto camera_to_lidar = tree.lookupTransform("PandarXT-32_0", "D455_1", tf2::TimePointZero);
    PointStamped out;
    tf2::doTransform(point(0, 0, 2), out, camera_to_lidar);
    EXPECT_NEAR(out.point.x, 2.332, 1e-9);
    EXPECT_NEAR(out.point.y, 0.083, 1e-9);
    EXPECT_NEAR(out.point.z, 0.327 - 0.493, 1e-9);   // below the LiDAR
}
