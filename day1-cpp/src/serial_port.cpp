#include "robot/serial_port.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <system_error>
#include <utility>

namespace robot {

SerialPort::SerialPort(const std::string& path) {
    fd_ = ::open(path.c_str(), O_RDWR | O_NOCTTY);  // borrow the port from the OS
    if (fd_ < 0)
        throw std::system_error(errno, std::generic_category(), "cannot open " + path);
}

SerialPort::~SerialPort() { close(); }  // give it back, automatically

SerialPort::SerialPort(SerialPort&& other) noexcept
    : fd_(std::exchange(other.fd_, -1)) {}  // take other's port, leave other with -1

SerialPort& SerialPort::operator=(SerialPort&& other) noexcept {
    if (this != &other) {                    // "a = std::move(a)" must not close the port
        close();                             // give back the port we had before
        fd_ = std::exchange(other.fd_, -1);  // then take other's
    }
    return *this;
}

void SerialPort::write(std::string_view data) {
    while (!data.empty()) {
        ssize_t n = ::write(fd_, data.data(), data.size());
        if (n < 0) throw std::system_error(errno, std::generic_category(), "write failed");
        data.remove_prefix(static_cast<size_t>(n));  // the OS may send only part: loop for the rest
    }
}

void SerialPort::close() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

}  // namespace robot
