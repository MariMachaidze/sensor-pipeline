#include <gtest/gtest.h>

#include <fcntl.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

#include "robot/serial_port.hpp"

using robot::SerialPort;

// How many files this program has open right now (one entry per open file in /dev/fd).
static int open_file_count() {
    int count = 0;
    for ([[maybe_unused]] auto& entry : std::filesystem::directory_iterator("/dev/fd")) ++count;
    return count;
}

// A fake serial port: a pseudo-terminal. The OS gives two connected ends, like a cable.
// SerialPort opens the "device end" by name; the test reads what arrives at the "far end".
// (Itself RAII: the far end is closed in the destructor.)
struct FakeSerialCable {
    int far_end = -1;
    std::string device_path;

    FakeSerialCable() {
        far_end = posix_openpt(O_RDWR | O_NOCTTY);
        if (far_end < 0 || grantpt(far_end) != 0 || unlockpt(far_end) != 0)
            throw std::runtime_error("cannot create fake serial port");
        device_path = ptsname(far_end);  // e.g. /dev/ttys004
    }
    ~FakeSerialCable() { ::close(far_end); }
};

// The compiler itself checks the copy/move rules.
static_assert(!std::is_copy_constructible_v<SerialPort>, "copying must be forbidden");
static_assert(!std::is_copy_assignable_v<SerialPort>, "copy-assign must be forbidden");
static_assert(std::is_nothrow_move_constructible_v<SerialPort>, "moving must be allowed");

TEST(SerialPort, OpenFileCountBackToSameAfterScope) {
    FakeSerialCable cable;
    int before = open_file_count();
    {
        SerialPort port(cable.device_path);
        EXPECT_TRUE(port.is_open());
        EXPECT_EQ(open_file_count(), before + 1);  // one more file open
    }  // <- destructor runs here
    EXPECT_EQ(open_file_count(), before);  // back to the same: nothing leaked
}

TEST(SerialPort, ClosedEvenWhenErrorThrown) {
    FakeSerialCable cable;
    int before = open_file_count();
    try {
        SerialPort port(cable.device_path);
        throw std::runtime_error("motor error halfway through");
    } catch (const std::runtime_error&) {
    }
    EXPECT_EQ(open_file_count(), before);
}

TEST(SerialPort, WriteArrivesAtOtherEnd) {
    FakeSerialCable cable;
    SerialPort port(cable.device_path);
    port.write("SPEED 1.5");

    char buf[64] = {};
    ssize_t n = ::read(cable.far_end, buf, sizeof(buf) - 1);
    ASSERT_GT(n, 0);
    EXPECT_EQ(std::string(buf, static_cast<size_t>(n)), "SPEED 1.5");
}

TEST(SerialPort, MoveHandsOverOwnership) {
    FakeSerialCable cable;
    int before = open_file_count();
    {
        SerialPort a(cable.device_path);
        SerialPort b = std::move(a);
        EXPECT_FALSE(a.is_open());  // a is empty now
        EXPECT_TRUE(b.is_open());   // b owns the port
        EXPECT_EQ(open_file_count(), before + 1);  // still ONE port, not two
    }  // both destructors run, but only b closes anything
    EXPECT_EQ(open_file_count(), before);
}

TEST(SerialPort, MoveAssignClosesTheOldPort) {
    FakeSerialCable cable;
    int before = open_file_count();
    SerialPort a(cable.device_path);
    SerialPort b(cable.device_path);
    EXPECT_EQ(open_file_count(), before + 2);
    b = std::move(a);  // b gives back its own port, then takes a's
    EXPECT_EQ(open_file_count(), before + 1);
}

TEST(SerialPort, BadPathThrowsAndLeaksNothing) {
    int before = open_file_count();
    EXPECT_THROW(SerialPort("/dev/no_such_robot"), std::system_error);
    EXPECT_EQ(open_file_count(), before);
}

TEST(SerialPort, ThousandOpensInALoopLeakNothing) {
    FakeSerialCable cable;
    int before = open_file_count();
    for (int i = 0; i < 1000; ++i) {
        SerialPort port(cable.device_path);  // open... and closed again at the end of each loop
        // No write here: nobody reads the far end, so after ~1 KB the cable's buffer would be
        // full and write() would wait forever. Real serial ports behave the same way.
    }
    EXPECT_EQ(open_file_count(), before);
}
