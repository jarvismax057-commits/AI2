#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc < 2) return 64;
    const std::string mode = argv[1];
    if (mode == "echo" && argc == 3) {
        std::cout << argv[2] << '\n';
        return 0;
    }
    if (mode == "cat" && argc == 2) {
        std::cout << std::cin.rdbuf();
        return 0;
    }
    if (mode == "sleep" && argc == 3) {
        const auto milliseconds = std::stoul(argv[2]);
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
        return 0;
    }
    return 64;
}
