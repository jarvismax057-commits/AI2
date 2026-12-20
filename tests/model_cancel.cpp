#include "personal_ai/llama_cpp_model.h"

#include <atomic>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: personal_ai_model_cancel <model.gguf>\n";
        return 64;
    }
    personal_ai::LlamaCppModel model;
    personal_ai::ModelSettings settings;
    settings.model_path = argv[1];
    settings.context_size = 1024;
    settings.threads = 2;
    if (auto loaded = model.load(settings); !loaded.ok()) {
        std::cerr << loaded.error() << '\n';
        return 2;
    }
    std::atomic_bool cancelled{false};
    auto generated = model.generate(
        "User: Write a long explanation of a topic.\nAssistant:",
        [&cancelled](const std::string&) {
            cancelled.store(true);
        },
        [&cancelled] { return cancelled.load(); },
        64);
    if (generated.ok()) {
        std::cerr << "Generation completed despite cancellation\n";
        return 3;
    }
    if (generated.error().find("cancelled") == std::string::npos) {
        std::cerr << generated.error() << '\n';
        return 4;
    }
    std::cout << "Real model cancellation succeeded\n";
    return 0;
}
