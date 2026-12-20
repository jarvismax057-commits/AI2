#include "personal_ai/application.h"

#include <cctype>
#include <iostream>
#include <string>
#include <vector>

namespace {

using personal_ai::Result;

Result<std::vector<std::string>> split_arguments(const std::string& line) {
    std::vector<std::string> arguments;
    std::string current;
    char quote = 0;
    for (const char character : line) {
        if (quote != 0) {
            if (character == quote) quote = 0;
            else current.push_back(character);
        } else if (character == '\"' || character == '\'') {
            quote = character;
        } else if (std::isspace(static_cast<unsigned char>(character))) {
            if (!current.empty()) {
                arguments.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(character);
        }
    }
    if (quote != 0) return Result<std::vector<std::string>>::from_error("Unclosed quote in command");
    if (!current.empty()) arguments.push_back(current);
    return Result<std::vector<std::string>>::from_value(std::move(arguments));
}

void print_usage() {
    std::cout << "Usage: personal_ai [--data-dir <directory>] [--command <command>]\n";
}

}

int main(int argc, char** argv) {
    std::filesystem::path data_directory = personal_ai::default_data_directory();
    std::string command_line;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h") {
            print_usage();
            return 0;
        }
        if (argument == "--data-dir" && index + 1 < argc) {
            data_directory = argv[++index];
        } else if (argument == "--command" && index + 1 < argc) {
            command_line = argv[++index];
            while (index + 1 < argc) command_line += " " + std::string(argv[++index]);
        } else {
            std::cerr << "Unknown or incomplete argument: " << argument << '\n';
            print_usage();
            return 64;
        }
    }

    personal_ai::Application application(data_directory);
    if (auto initialized = application.initialize(); !initialized.ok()) {
        std::cerr << "Initialization failed: " << initialized.error() << '\n';
        return 1;
    }

    if (!command_line.empty()) {
        auto arguments = split_arguments(command_line);
        if (!arguments.ok()) {
            std::cerr << arguments.error() << '\n';
            return 64;
        }
        if (auto result = application.execute(arguments.get(), std::cout); !result.ok()) {
            std::cerr << "Error: " << result.error() << '\n';
            return 1;
        }
        return 0;
    }

    std::cout << "Personal AI. Type help for commands or quit to exit.\n";
    std::string line;
    while (true) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) break;
        auto arguments = split_arguments(line);
        if (!arguments.ok()) {
            std::cerr << "Error: " << arguments.error() << '\n';
            continue;
        }
        if (arguments.get().empty()) continue;
        if (arguments.get()[0] == "quit" || arguments.get()[0] == "exit") break;
        if (auto result = application.execute(arguments.get(), std::cout); !result.ok()) {
            std::cerr << "Error: " << result.error() << '\n';
        }
    }
    return 0;
}
