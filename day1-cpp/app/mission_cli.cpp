// Usage:
//   mission add "Inspect shelf A"
//   mission start <id> | done <id> | fail <id>
//   mission list
#include <exception>
#include <iostream>
#include <string>

#include "robot/mission.hpp"

const std::string kFile = "missions.json";  // saved in the folder you run it from

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "usage: mission add <name> | start <id> | done <id> | fail <id> | list\n";
        return 1;
    }
    std::string command = argv[1];

    robot::MissionTracker tracker;
    try {
        tracker.load(kFile);

        if (command == "list") {
            for (const robot::Mission& m : tracker.all())
                std::cout << m.id() << "  " << robot::to_string(m.status()) << "  " << m.name() << "\n";
            return 0;
        }

        if (argc < 3) {
            std::cerr << "'" << command << "' needs one more word\n";
            return 1;
        }
        std::string arg = argv[2];

        if (command == "add") {
            int id = tracker.add(arg);
            std::cout << "added mission " << id << "\n";
        } else if (command == "start") {
            tracker.get(std::stoi(arg)).start();
        } else if (command == "done") {
            tracker.get(std::stoi(arg)).finish();
        } else if (command == "fail") {
            tracker.get(std::stoi(arg)).fail();
        } else {
            std::cerr << "unknown command: " << command << "\n";
            return 1;
        }

        tracker.save(kFile);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
