#include "personal_ai/model_factory.h"

#ifdef PERSONAL_AI_HAS_LLAMACPP
#include "personal_ai/llama_cpp_model.h"
#endif

namespace personal_ai {
namespace {

#ifndef PERSONAL_AI_HAS_LLAMACPP
class UnavailableTextModel final : public TextModel {
public:
    Result<void> load(const ModelSettings&) override {
        return Result<void>::from_error("llama.cpp inference backend is not built; rebuild with PERSONAL_AI_ENABLE_LLAMACPP=ON");
    }

    Result<void> unload() override {
        return Result<void>::success();
    }

    bool is_loaded() const override {
        return false;
    }

    Result<std::string> generate(
        const std::string&,
        const TokenCallback&,
        const CancelCallback&,
        std::size_t) override {
        return Result<std::string>::from_error("No inference backend is available; install and select a local GGUF model and build with llama.cpp support");
    }
};
#endif

}

std::unique_ptr<TextModel> create_text_model() {
#ifdef PERSONAL_AI_HAS_LLAMACPP
    return std::make_unique<LlamaCppModel>();
#else
    return std::make_unique<UnavailableTextModel>();
#endif
}

std::string inference_backend_name() {
#ifdef PERSONAL_AI_HAS_LLAMACPP
    return "llama.cpp";
#else
    return "unavailable";
#endif
}

}
