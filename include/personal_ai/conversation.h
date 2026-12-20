#pragma once

#include "personal_ai/memory.h"
#include "personal_ai/result.h"
#include "personal_ai/settings.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace personal_ai {

enum class Role {
    user,
    assistant,
};

struct ChatMessage {
    Role role = Role::user;
    std::string content;
};

class ContextManager {
public:
    explicit ContextManager(std::size_t max_messages = 20, std::size_t max_characters = 12000);

    void add(Role role, std::string content);
    void clear();
    const std::vector<ChatMessage>& messages() const;
    std::string build_prompt(const std::string& system_prompt, const std::string& user_message) const;

private:
    std::size_t max_messages_;
    std::size_t max_characters_;
    std::vector<ChatMessage> messages_;
};

class PromptBuilder {
public:
    static std::string system_prompt(const AppSettings& settings, const std::vector<MemoryRecord>& approved_memories);
};

using TokenCallback = std::function<void(const std::string&)>;
using CancelCallback = std::function<bool()>;

class TextModel {
public:
    virtual ~TextModel() = default;

    virtual Result<void> load(const ModelSettings& settings) = 0;
    virtual Result<void> unload() = 0;
    virtual bool is_loaded() const = 0;
    virtual Result<std::string> generate(
        const std::string& prompt,
        const TokenCallback& on_token,
        const CancelCallback& cancelled,
        std::size_t max_tokens = 256) = 0;
    virtual Result<std::vector<std::string>> supported_languages() const;
    virtual Result<std::string> generate_chat(
        const std::string& system_prompt,
        const std::vector<ChatMessage>& history,
        const std::string& user_message,
        const TokenCallback& on_token,
        const CancelCallback& cancelled,
        std::size_t max_tokens = 256);
};

class ConversationService {
public:
    ConversationService(TextModel& model, ContextManager context = ContextManager{});

    Result<std::string> send(
        const std::string& user_message,
        const AppSettings& settings,
        const std::vector<MemoryRecord>& approved_memories,
        const TokenCallback& on_token = {},
        const CancelCallback& cancelled = {});

    void clear();

private:
    TextModel& model_;
    ContextManager context_;
};

}
