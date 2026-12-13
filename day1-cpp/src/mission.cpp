#include "robot/mission.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

namespace robot {

std::string to_string(Status s) {
    switch (s) {
        case Status::Pending: return "Pending";
        case Status::Active: return "Active";
        case Status::Done: return "Done";
        case Status::Failed: return "Failed";
    }
    return "Unknown";
}

Status status_from_string(const std::string& text) {
    if (text == "Pending") return Status::Pending;
    if (text == "Active") return Status::Active;
    if (text == "Done") return Status::Done;
    if (text == "Failed") return Status::Failed;
    throw std::invalid_argument("unknown status: " + text);
}

// ---- Mission ----

Mission::Mission(int id, std::string name, Status status)
    : id_(id), name_(std::move(name)), status_(status) {}

void Mission::start() {
    if (status_ != Status::Pending)
        throw std::logic_error("mission " + std::to_string(id_) + " is " +
                               to_string(status_) + ", only Pending missions can start");
    status_ = Status::Active;
}

void Mission::finish() {
    if (status_ != Status::Active)
        throw std::logic_error("mission " + std::to_string(id_) + " is " +
                               to_string(status_) + ", only Active missions can finish");
    status_ = Status::Done;
}

void Mission::fail() {
    if (status_ != Status::Active)
        throw std::logic_error("mission " + std::to_string(id_) + " is " +
                               to_string(status_) + ", only Active missions can fail");
    status_ = Status::Failed;
}

// ---- MissionTracker ----

int MissionTracker::add(const std::string& name) {
    int id = next_id_++;
    missions_.emplace_back(id, name);
    return id;
}

Mission& MissionTracker::get(int id) {
    for (Mission& m : missions_)
        if (m.id() == id) return m;
    throw std::out_of_range("no mission with id " + std::to_string(id));
}

void MissionTracker::save(const std::string& path) const {
    nlohmann::json list = nlohmann::json::array();
    for (const Mission& m : missions_)
        list.push_back({{"id", m.id()}, {"name", m.name()}, {"status", to_string(m.status())}});
    std::ofstream(path) << list.dump(2) << "\n";
}

void MissionTracker::load(const std::string& path) {
    missions_.clear();
    next_id_ = 1;
    if (!std::filesystem::exists(path)) return;  // first run: nothing saved yet

    nlohmann::json list = nlohmann::json::parse(std::ifstream(path));
    for (const auto& item : list) {
        int id = item.at("id").get<int>();
        missions_.emplace_back(id, item.at("name").get<std::string>(),
                               status_from_string(item.at("status").get<std::string>()));
        if (id >= next_id_) next_id_ = id + 1;  // new ids continue after the biggest one
    }
}

}  // namespace robot
