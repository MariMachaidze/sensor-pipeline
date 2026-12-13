#pragma once

#include <string>
#include <vector>

namespace robot {

// The 4 states a mission can be in.
enum class Status { Pending, Active, Done, Failed };

std::string to_string(Status s);                     // Status::Done -> "Done"
Status status_from_string(const std::string& text);  // "Done" -> Status::Done

// One mission: an id, a name, and its current status.
class Mission {
public:
    Mission(int id, std::string name, Status status = Status::Pending);

    int id() const { return id_; }
    const std::string& name() const { return name_; }
    Status status() const { return status_; }

    void start();   // Pending -> Active
    void finish();  // Active  -> Done
    void fail();    // Active  -> Failed

private:
    int id_;
    std::string name_;
    Status status_;
};

// The list of all missions, which can be saved to and loaded from a JSON file.
class MissionTracker {
public:
    int add(const std::string& name);  // returns the new mission's id
    Mission& get(int id);              // throws if there is no such id
    const std::vector<Mission>& all() const { return missions_; }

    void save(const std::string& path) const;
    void load(const std::string& path);  // no file yet = empty list

private:
    std::vector<Mission> missions_;
    int next_id_ = 1;
};

}  // namespace robot
