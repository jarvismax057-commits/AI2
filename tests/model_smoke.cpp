#include "personal_ai/llama_cpp_model.h"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: personal_ai_model_smoke <model.gguf>\n";
        return 64;
    }
    personal_ai::LlamaCppModel model;
    personal_ai::ModelSettings settings;
    settings.model_path = argv[1];
    settings.context_size = 1024;
    settings.threads = 2;
    settings.use_gpu = false;
    auto loaded = model.load(settings);
    if (!loaded.ok()) {
        std::cerr << loaded.error() << '\n';
        return 2;
    }
    std::string streamed;
    auto generated = model.generate(
        "User: Say hello in one short sentence.\nAssistant:",
        [&streamed](const std::string& token) {
            streamed += token;
            std::cout << token << std::flush;
        },
        [] { return false; },
        32);
    if (!generated.ok()) {
        std::cerr << generated.error() << '\n';
        return 3;
    }
    if (generated.get().empty() || streamed != generated.get()) {
        std::cerr << "Model returned an empty or inconsistent response\n";
        return 4;
    }
    std::cout << "\nReal model inference succeeded\n";
    return 0;
}
