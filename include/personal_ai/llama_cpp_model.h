#pragma once

#include "personal_ai/conversation.h"

#include <memory>

namespace personal_ai {

class LlamaCppModel final : public TextModel {
public:
    LlamaCppModel();
    ~LlamaCppModel() override;

    Result<void> load(const ModelSettings& settings) override;
    Result<void> unload() override;
    bool is_loaded() const override;
    Result<std::string> generate(
        const std::string& prompt,
        const TokenCallback& on_token,
        const CancelCallback& cancelled,
        std::size_t max_tokens = 256) override;
    Result<std::vector<std::string>> supported_languages() const override;
    Result<std::string> generate_chat(
        const std::string& system_prompt,
        const std::vector<ChatMessage>& history,
        const std::string& user_message,
        const TokenCallback& on_token,
        const CancelCallback& cancelled,
        std::size_t max_tokens = 256) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
