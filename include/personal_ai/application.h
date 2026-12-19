#pragma once

#include "personal_ai/actions.h"
#include "personal_ai/conversation.h"
#include "personal_ai/development.h"
#include "personal_ai/memory.h"
#include "personal_ai/model_factory.h"
#include "personal_ai/settings.h"

#include <filesystem>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace personal_ai {

class Application {
public:
    explicit Application(std::filesystem::path data_directory);

    Result<void> initialize();
    Result<void> execute(
        const std::vector<std::string>& arguments,
        std::ostream& output,
        const TokenCallback& token_callback = {},
        const CancelCallback& cancel_callback = {});

private:
    Result<void> ensure_model_loaded();
    Result<void> save_settings();

    std::filesystem::path data_directory_;
    SettingsStore settings_store_;
    AppSettings settings_;
    MemoryStore memory_store_;
    PermissionManager permission_manager_;
    ActionEngine action_engine_;
    std::unique_ptr<TextModel> model_;
    ConversationService conversation_;
    std::optional<DevelopmentWorkspace> development_;
};

}
