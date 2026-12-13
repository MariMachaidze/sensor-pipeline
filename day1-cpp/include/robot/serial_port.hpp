#pragma once

#include <string>
#include <string_view>

namespace robot {

// Owns one open serial port. Opens in the constructor, closes in the destructor (RAII).
class SerialPort {
public:
    explicit SerialPort(const std::string& path);  // throws std::system_error if it can't open
    ~SerialPort();

    // Copying is forbidden: two objects must never own the same port.
    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;

    // Moving is allowed: ownership is handed over, the old object becomes empty.
    SerialPort(SerialPort&& other) noexcept;
    SerialPort& operator=(SerialPort&& other) noexcept;

    bool is_open() const { return fd_ >= 0; }
    void write(std::string_view data);  // send bytes down the wire

private:
    void close() noexcept;
    int fd_ = -1;  // the OS's number for the open port; -1 means "owns nothing"
};

}  // namespace robot
