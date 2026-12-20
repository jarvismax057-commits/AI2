#pragma once

#include "personal_ai/result.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace personal_ai {

enum class Permission {
    read_files,
    write_files,
    delete_files,
};

struct PermissionRule {
    Permission permission = Permission::read_files;
    std::filesystem::path root;
};

const char* permission_name(Permission permission);

class PermissionManager {
public:
    explicit PermissionManager(std::filesystem::path storage_file);

    Result<void> load();
    Result<void> save() const;
    Result<void> grant(Permission permission, const std::filesystem::path& root);
    Result<void> revoke(Permission permission, const std::filesystem::path& root);
    Result<void> require(Permission permission, const std::filesystem::path& target) const;
    const std::vector<PermissionRule>& rules() const;

private:
    std::filesystem::path storage_file_;
    std::vector<PermissionRule> rules_;
};

enum class ActionStatus {
    succeeded,
    failed,
    denied,
};

const char* action_status_name(ActionStatus status);

struct ActionRecord {
    std::uint64_t id = 0;
    std::string action;
    std::string target;
    ActionStatus status = ActionStatus::failed;
    std::string result;
    std::string timestamp;
    std::string data;
};

class ActionEngine {
public:
    ActionEngine(PermissionManager& permissions, std::filesystem::path audit_log);

    Result<void> load_history();
    const std::vector<ActionRecord>& history() const;

    Result<ActionRecord> read_file(const std::filesystem::path& path, std::size_t max_bytes = 1024 * 1024);
    Result<ActionRecord> write_file(const std::filesystem::path& path, const std::string& content, bool overwrite = false);
    Result<ActionRecord> create_directory(const std::filesystem::path& path);
    Result<ActionRecord> delete_file(const std::filesystem::path& path, bool confirmed = false);
    Result<ActionRecord> list_directory(const std::filesystem::path& path);

private:
    Result<ActionRecord> emit(ActionRecord record);
    Result<ActionRecord> deny(const std::string& action, const std::filesystem::path& target, const std::string& message);
    Result<ActionRecord> fail(const std::string& action, const std::filesystem::path& target, const std::string& message);

    PermissionManager& permissions_;
    std::filesystem::path audit_log_;
    std::vector<ActionRecord> history_;
    std::uint64_t next_id_ = 1;
};

}
