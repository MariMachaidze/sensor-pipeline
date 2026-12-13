// Prediction 2: open a file 1,000 times and never close it.
#include <fcntl.h>
#include <sys/resource.h>

#include <cerrno>
#include <cstring>
#include <iostream>

int main() {
    rlimit limit{};
    getrlimit(RLIMIT_NOFILE, &limit);
    std::cout << "this program may have at most " << limit.rlim_cur << " files open\n";

    for (int i = 1; i <= 1000; ++i) {
        int fd = open("/dev/null", O_RDONLY);  // borrow... and never give back
        if (fd < 0) {
            std::cout << "open number " << i << " FAILED: " << std::strerror(errno) << "\n";
            return 1;
        }
    }
    std::cout << "all 1000 opens worked\n";
    return 0;
}
