// Day 3 step 2: every camera is made BY NAME through pluginlib, exactly like the node does it.
#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <set>
#include <stdexcept>
#include <string>

#include "camera_hal/camera.hpp"
#include "pluginlib/class_loader.hpp"

using camera_hal::Camera;
using camera_hal::Frame;
using camera_hal::Settings;

namespace {
std::string from_env(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return value ? value : fallback;
}
const std::string kBag = from_env("R2B_BAG", "/data/r2b_hallway");          // the real recording
const std::string kVideo = from_env("HALLWAY_VIDEO", "/videos/hallway.mp4"); // made from it
}  // namespace

class CameraTest : public ::testing::Test {
protected:
    // Made first, destroyed last: it must outlive every camera it made.
    pluginlib::ClassLoader<Camera> loader{"camera_hal", "camera_hal::Camera"};

    pluginlib::UniquePtr<Camera> make(const std::string& type, const Settings& settings) {
        auto camera = loader.createUniqueInstance(type);
        camera->open(settings);
        return camera;
    }
};

TEST_F(CameraTest, AllFourCamerasAreInstalled) {
    const auto names = loader.getDeclaredClasses();
    const std::set<std::string> found(names.begin(), names.end());
    for (const char* name : {"camera_hal::SimCamera", "camera_hal::VideoFileCamera",
                             "camera_hal::RecordedCamera", "camera_hal::MockCamera"})
        EXPECT_TRUE(found.count(name)) << name << " is not on pluginlib's list";
}

TEST_F(CameraTest, AnUnknownNameIsAClearError) {
    EXPECT_THROW(loader.createUniqueInstance("camera_hal::NoSuchCamera"), pluginlib::PluginlibException);
}

TEST_F(CameraTest, MockCameraNumbersItsPictures) {
    Settings settings;
    settings.width = 4;
    settings.height = 2;
    auto camera = make("camera_hal::MockCamera", settings);
    Frame frame;
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(camera->grab(frame));
        EXPECT_EQ(frame.data.size(), 4u * 2u * 3u);   // width x height x 3 colours
        EXPECT_EQ(frame.data.front(), i) << "picture " << i;
        EXPECT_EQ(frame.data.back(), i);
    }
}

TEST_F(CameraTest, MockCameraCanActUnplugged) {
    Settings settings;
    settings.fail_after = 2;
    auto camera = make("camera_hal::MockCamera", settings);
    Frame frame;
    EXPECT_TRUE(camera->grab(frame));
    EXPECT_TRUE(camera->grab(frame));
    EXPECT_FALSE(camera->grab(frame)) << "after 2 pictures it must stop";
}

TEST_F(CameraTest, SimCameraMakesMovingPictures) {
    Settings settings;
    settings.width = 320;
    settings.height = 240;
    auto camera = make("camera_hal::SimCamera", settings);
    Frame first, second;
    ASSERT_TRUE(camera->grab(first));
    ASSERT_TRUE(camera->grab(second));
    EXPECT_EQ(first.width, 320);
    EXPECT_EQ(first.height, 240);
    EXPECT_EQ(first.encoding, "bgr8");
    EXPECT_EQ(first.data.size(), 320u * 240u * 3u);
    EXPECT_NE(first.data, second.data) << "the square should have moved";
}

TEST_F(CameraTest, BadSettingsGiveAClearMessage) {
    Settings no_size;
    no_size.width = 0;
    EXPECT_THROW(make("camera_hal::SimCamera", no_size), std::runtime_error);

    Settings no_file;
    no_file.path = "/nowhere/missing.mp4";
    try {
        make("camera_hal::VideoFileCamera", no_file);
        FAIL() << "a missing file must throw";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find("/nowhere/missing.mp4"), std::string::npos)
            << "the message should name the file: " << e.what();
    }
}

TEST_F(CameraTest, RecordedCameraGivesTheRealHawkPictures) {
    if (!std::filesystem::exists(kBag)) GTEST_SKIP() << "no recording at " << kBag;
    Settings settings;
    settings.path = kBag;
    settings.topic = "hawk_0_left_rgb_image";
    auto camera = make("camera_hal::RecordedCamera", settings);
    Frame frame;
    ASSERT_TRUE(camera->grab(frame));
    EXPECT_EQ(frame.width, 1920);
    EXPECT_EQ(frame.height, 1200);
    EXPECT_EQ(frame.encoding, "rgb8");
    EXPECT_EQ(frame.data.size(), 1920u * 1200u * 3u);
    for (int i = 1; i < 160; ++i) ASSERT_TRUE(camera->grab(frame)) << "loop: picture " << i;   // 150 + 10
}

TEST_F(CameraTest, RecordedCameraWithoutLoopStopsAtTheEnd) {
    if (!std::filesystem::exists(kBag)) GTEST_SKIP() << "no recording at " << kBag;
    Settings settings;
    settings.path = kBag;
    settings.topic = "hawk_0_left_rgb_image";
    settings.loop = false;
    auto camera = make("camera_hal::RecordedCamera", settings);
    Frame frame;
    int pictures = 0;
    while (camera->grab(frame)) ++pictures;
    EXPECT_EQ(pictures, 150);
}

TEST_F(CameraTest, RecordedCameraNamesAMissingTopic) {
    if (!std::filesystem::exists(kBag)) GTEST_SKIP() << "no recording at " << kBag;
    Settings settings;
    settings.path = kBag;
    settings.topic = "no_such_camera";
    EXPECT_THROW(make("camera_hal::RecordedCamera", settings), std::runtime_error);
}

TEST_F(CameraTest, VideoFileCameraPlaysTheHallwayVideo) {
    if (!std::filesystem::exists(kVideo)) GTEST_SKIP() << "no video at " << kVideo;
    Settings settings;
    settings.path = kVideo;
    auto camera = make("camera_hal::VideoFileCamera", settings);
    Frame frame;
    ASSERT_TRUE(camera->grab(frame));
    EXPECT_EQ(frame.width, 960);
    EXPECT_EQ(frame.height, 600);
    EXPECT_EQ(frame.encoding, "bgr8");
}
