#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>

#include "robot/mission.hpp"

using robot::MissionTracker;
using robot::Status;

// command: add
TEST(MissionTracker, AddGivesNewIdsInOrder) {
    MissionTracker t;
    EXPECT_EQ(t.add("Inspect shelf"), 1);
    EXPECT_EQ(t.add("Inspect shelf"), 2);  // same name, still a new mission
    EXPECT_EQ(t.all().size(), 2u);
    EXPECT_EQ(t.get(1).status(), Status::Pending);
}

// command: start
TEST(MissionTracker, StartMakesItActive) {
    MissionTracker t;
    int id = t.add("Charge battery");
    t.get(id).start();
    EXPECT_EQ(t.get(id).status(), Status::Active);
}

// command: done
TEST(MissionTracker, DoneAfterStart) {
    MissionTracker t;
    int id = t.add("Deliver box");
    t.get(id).start();
    t.get(id).finish();
    EXPECT_EQ(t.get(id).status(), Status::Done);
}

// command: fail
TEST(MissionTracker, FailAfterStart) {
    MissionTracker t;
    int id = t.add("Open door");
    t.get(id).start();
    t.get(id).fail();
    EXPECT_EQ(t.get(id).status(), Status::Failed);
}

// command: done on a mission that never started -> error
TEST(MissionTracker, CannotFinishPendingMission) {
    MissionTracker t;
    int id = t.add("Deliver box");
    EXPECT_THROW(t.get(id).finish(), std::logic_error);
}

// any command with an id that doesn't exist -> error
TEST(MissionTracker, UnknownIdThrows) {
    MissionTracker t;
    EXPECT_THROW(t.get(7), std::out_of_range);
}

// command: list (after save + load, everything is still there)
TEST(MissionTracker, SaveThenLoadKeepsEverything) {
    std::string path = (std::filesystem::temp_directory_path() / "missions_test.json").string();
    {
        MissionTracker t;
        t.add("Inspect shelf");
        int id = t.add("Deliver box");
        t.get(id).start();
        t.save(path);
    }
    MissionTracker loaded;
    loaded.load(path);
    ASSERT_EQ(loaded.all().size(), 2u);
    EXPECT_EQ(loaded.get(2).name(), "Deliver box");
    EXPECT_EQ(loaded.get(2).status(), Status::Active);
    EXPECT_EQ(loaded.add("New one"), 3);  // ids continue after the loaded ones
    std::filesystem::remove(path);
}
