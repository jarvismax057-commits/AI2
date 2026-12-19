#pragma once

#include "personal_ai/result.h"

#include <filesystem>
#include <string>
#include <vector>

namespace personal_ai {

struct DevelopmentChange {
    std::filesystem::path relative_path;
    std::string original;
    std::string modified;
};

class DevelopmentWorkspace {
public:
    DevelopmentWorkspace(std::filesystem::path source_root, std::filesystem::path workspace_root);

    Result<void> initialize();
    Result<void> propose_change(const std::filesystem::path& relative_path, const std::string& modified_content);
    const std::vector<DevelopmentChange>& changes() const;
    Result<std::string> diff() const;
    Result<std::string> run_checks(bool owner_approved);
    Result<void> reset_workspace();
    Result<void> approve(bool owner_approved);
    Result<void> rollback();
    bool is_initialized() const;
    bool is_approved() const;

private:
    std::filesystem::path source_root_;
    std::filesystem::path workspace_root_;
    std::vector<DevelopmentChange> changes_;
    bool initialized_ = false;
    bool approved_ = false;
};

}
