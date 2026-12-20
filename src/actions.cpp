#include "personal_ai/actions.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#endif

namespace personal_ai {
namespace {

std::string utc_now() {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    std::ostringstream output;
    output << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return output.str();
}

bool path_within(const std::filesystem::path& root, const std::filesystem::path& target) {
    auto root_part = root.begin();
    auto target_part = target.begin();
    for (; root_part != root.end(); ++root_part, ++target_part) {
        if (target_part == target.end() || *root_part != *target_part) {
            return false;
        }
    }
    return true;
}

Result<void> write_text_file(const std::filesystem::path& path, const std::string& content, bool append = false) {
    std::error_code error;
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return Result<void>::from_error("Could not create audit directory: " + error.message());
        }
    }
    std::ofstream output(path, std::ios::binary | (append ? std::ios::app : std::ios::trunc));
    if (!output) {
        return Result<void>::from_error("Could not write permission or audit file");
    }
    output << content;
    output.close();
    if (!output) {
        return Result<void>::from_error("Could not flush permission or audit file");
    }
    return Result<void>::success();
}

Result<void> replace_file(const std::filesystem::path& temporary, const std::filesystem::path& destination) {
#ifdef _WIN32
    if (MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) {
        return Result<void>::success();
    }
    const auto error = std::error_code(static_cast<int>(GetLastError()), std::system_category());
    return Result<void>::from_error("Could not replace file: " + error.message());
#else
    std::error_code error;
    std::filesystem::rename(temporary, destination, error);
    if (error) return Result<void>::from_error("Could not replace file: " + error.message());
    return Result<void>::success();
#endif
}

}

const char* permission_name(Permission permission) {
    switch (permission) {
    case Permission::read_files:
        return "read_files";
    case Permission::write_files:
        return "write_files";
    case Permission::delete_files:
        return "delete_files";
    }
    return "unknown";
}

PermissionManager::PermissionManager(std::filesystem::path storage_file)
    : storage_file_(std::move(storage_file)) {}

Result<void> PermissionManager::load() {
    rules_.clear();
    std::error_code error;
    if (!std::filesystem::exists(storage_file_, error)) {
        return error ? Result<void>::from_error("Could not inspect permissions file: " + error.message()) : Result<void>::success();
    }
    std::ifstream input(storage_file_);
    if (!input) {
        return Result<void>::from_error("Could not open permissions file");
    }
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            return Result<void>::from_error("Invalid permissions file");
        }
        const auto name = line.substr(0, separator);
        Permission permission;
        if (name == "read_files") {
            permission = Permission::read_files;
        } else if (name == "write_files") {
            permission = Permission::write_files;
        } else if (name == "delete_files") {
            permission = Permission::delete_files;
        } else {
            return Result<void>::from_error("Unknown permission in permissions file");
        }
        std::istringstream value(line.substr(separator + 1));
        std::string root;
        value >> std::quoted(root);
        if (value.fail()) {
            return Result<void>::from_error("Invalid permission root");
        }
        rules_.push_back(PermissionRule{permission, std::filesystem::path(root)});
    }
    return Result<void>::success();
}

Result<void> PermissionManager::save() const {
    std::ostringstream content;
    for (const auto& rule : rules_) {
        content << permission_name(rule.permission) << '=' << std::quoted(rule.root.string()) << '\n';
    }
    auto temporary = storage_file_;
    temporary += ".tmp";
    if (auto result = write_text_file(temporary, content.str()); !result.ok()) {
        return result;
    }
    return replace_file(temporary, storage_file_);
}

Result<void> PermissionManager::grant(Permission permission, const std::filesystem::path& root) {
    std::error_code error;
    if (!std::filesystem::is_directory(root, error) || error) {
        return Result<void>::from_error("Permission root must be an existing directory");
    }
    const auto normalized = std::filesystem::weakly_canonical(root, error);
    if (error) {
        return Result<void>::from_error("Could not normalize permission root: " + error.message());
    }
    const auto previous = rules_;
    const auto existing = std::find_if(rules_.begin(), rules_.end(), [&](const PermissionRule& rule) {
        return rule.permission == permission && rule.root == normalized;
    });
    if (existing == rules_.end()) {
        rules_.push_back(PermissionRule{permission, normalized});
    }
    if (auto result = save(); !result.ok()) {
        rules_ = previous;
        return result;
    }
    return Result<void>::success();
}

Result<void> PermissionManager::revoke(Permission permission, const std::filesystem::path& root) {
    std::error_code error;
    const auto normalized = std::filesystem::weakly_canonical(root, error);
    if (error) {
        return Result<void>::from_error("Could not normalize permission root: " + error.message());
    }
    const auto previous = rules_;
    rules_.erase(std::remove_if(rules_.begin(), rules_.end(), [&](const PermissionRule& rule) {
        return rule.permission == permission && rule.root == normalized;
    }), rules_.end());
    if (auto result = save(); !result.ok()) {
        rules_ = previous;
        return result;
    }
    return Result<void>::success();
}

Result<void> PermissionManager::require(Permission permission, const std::filesystem::path& target) const {
    std::error_code error;
    const auto normalized_target = std::filesystem::weakly_canonical(target, error);
    if (error) {
        return Result<void>::from_error("Could not resolve action target: " + error.message());
    }
    for (const auto& rule : rules_) {
        if (rule.permission == permission && path_within(rule.root, normalized_target)) {
            return Result<void>::success();
        }
    }
    return Result<void>::from_error(std::string("Permission denied: ") + permission_name(permission) + " on " + target.string());
}

const std::vector<PermissionRule>& PermissionManager::rules() const {
    return rules_;
}

const char* action_status_name(ActionStatus status) {
    switch (status) {
    case ActionStatus::succeeded:
        return "succeeded";
    case ActionStatus::failed:
        return "failed";
    case ActionStatus::denied:
        return "denied";
    }
    return "failed";
}

ActionEngine::ActionEngine(PermissionManager& permissions, std::filesystem::path audit_log)
    : permissions_(permissions), audit_log_(std::move(audit_log)) {}

Result<void> ActionEngine::load_history() {
    history_.clear();
    next_id_ = 1;
    std::error_code error;
    if (!std::filesystem::exists(audit_log_, error)) {
        return error ? Result<void>::from_error("Could not inspect action history: " + error.message()) : Result<void>::success();
    }
    std::ifstream input(audit_log_);
    if (!input) {
        return Result<void>::from_error("Could not open action history");
    }
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        std::istringstream parser(line);
        ActionRecord record;
        std::string status;
        parser >> record.id >> record.action >> status;
        parser >> std::quoted(record.target) >> std::quoted(record.result) >> std::quoted(record.timestamp);
        if (parser.fail()) {
            return Result<void>::from_error("Invalid action history entry");
        }
        record.status = status == "succeeded" ? ActionStatus::succeeded : status == "denied" ? ActionStatus::denied : ActionStatus::failed;
        history_.push_back(std::move(record));
        next_id_ = std::max(next_id_, record.id + 1);
    }
    return Result<void>::success();
}

const std::vector<ActionRecord>& ActionEngine::history() const {
    return history_;
}

Result<ActionRecord> ActionEngine::emit(ActionRecord record) {
    record.id = next_id_++;
    record.timestamp = utc_now();
    history_.push_back(record);
    std::ostringstream line;
    line << record.id << '\t' << record.action << '\t' << action_status_name(record.status) << '\t'
         << std::quoted(record.target) << '\t' << std::quoted(record.result) << '\t' << std::quoted(record.timestamp) << '\n';
    if (auto result = write_text_file(audit_log_, line.str(), true); !result.ok()) {
        return Result<ActionRecord>::from_error("Action could not be audited: " + result.error());
    }
    if (record.status != ActionStatus::succeeded) {
        return Result<ActionRecord>::from_error(record.result);
    }
    return Result<ActionRecord>::from_value(std::move(record));
}

Result<ActionRecord> ActionEngine::deny(const std::string& action, const std::filesystem::path& target, const std::string& message) {
    return emit(ActionRecord{0, action, target.string(), ActionStatus::denied, message, "", ""});
}

Result<ActionRecord> ActionEngine::fail(const std::string& action, const std::filesystem::path& target, const std::string& message) {
    return emit(ActionRecord{0, action, target.string(), ActionStatus::failed, message, "", ""});
}

Result<ActionRecord> ActionEngine::read_file(const std::filesystem::path& path, std::size_t max_bytes) {
    if (auto result = permissions_.require(Permission::read_files, path); !result.ok()) {
        return deny("read_file", path, result.error());
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error) || error) {
        return fail("read_file", path, "Target is not a readable regular file");
    }
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > max_bytes) {
        return fail("read_file", path, "File is unreadable or exceeds the read size limit");
    }
    std::ifstream input(path, std::ios::binary);
    std::string content(static_cast<std::size_t>(size), '\0');
    if (size > 0) {
        input.read(content.data(), static_cast<std::streamsize>(size));
    }
    if (!input && size > 0) {
        return fail("read_file", path, "Could not read complete file");
    }
    auto record = ActionRecord{0, "read_file", path.string(), ActionStatus::succeeded, "Read and verified " + std::to_string(size) + " bytes", "", content};
    return emit(std::move(record));
}

Result<ActionRecord> ActionEngine::write_file(const std::filesystem::path& path, const std::string& content, bool overwrite) {
    if (auto result = permissions_.require(Permission::write_files, path); !result.ok()) {
        return deny("write_file", path, result.error());
    }
    std::error_code error;
    const bool exists = std::filesystem::exists(path, error);
    if (error) {
        return fail("write_file", path, "Could not inspect target: " + error.message());
    }
    if (exists && !overwrite) {
        return fail("write_file", path, "Refusing to overwrite an existing file without explicit approval");
    }
    if (exists && std::filesystem::is_directory(path, error)) {
        return fail("write_file", path, "Target is a directory");
    }
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return fail("write_file", path, "Could not create parent directory: " + error.message());
        }
    }
    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << content;
        output.close();
        if (!output) {
            return fail("write_file", path, "Could not write temporary file");
        }
    }
    if (auto replaced = replace_file(temporary, path); !replaced.ok()) {
        return fail("write_file", path, replaced.error());
    }
    std::ifstream verify(path, std::ios::binary);
    std::string verified((std::istreambuf_iterator<char>(verify)), std::istreambuf_iterator<char>());
    if (!verify && !verified.empty()) {
        return fail("write_file", path, "Could not verify written file");
    }
    if (verified != content) {
        return fail("write_file", path, "Written content did not match verification");
    }
    return emit(ActionRecord{0, "write_file", path.string(), ActionStatus::succeeded, "Wrote and verified " + std::to_string(content.size()) + " bytes", "", ""});
}

Result<ActionRecord> ActionEngine::create_directory(const std::filesystem::path& path) {
    if (auto result = permissions_.require(Permission::write_files, path); !result.ok()) {
        return deny("create_directory", path, result.error());
    }
    std::error_code error;
    std::filesystem::create_directories(path, error);
    if (error || !std::filesystem::is_directory(path, error)) {
        return fail("create_directory", path, "Directory creation could not be verified");
    }
    return emit(ActionRecord{0, "create_directory", path.string(), ActionStatus::succeeded, "Directory creation verified", "", ""});
}

Result<ActionRecord> ActionEngine::delete_file(const std::filesystem::path& path, bool confirmed) {
    if (auto result = permissions_.require(Permission::delete_files, path); !result.ok()) {
        return deny("delete_file", path, result.error());
    }
    if (!confirmed) {
        return deny("delete_file", path, "Delete requires explicit owner confirmation");
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error) && !std::filesystem::is_symlink(path, error)) {
        return fail("delete_file", path, "Refusing to delete a non-file or unverifiable target");
    }
    std::filesystem::remove(path, error);
    if (error || std::filesystem::exists(path, error)) {
        return fail("delete_file", path, "File deletion could not be verified");
    }
    return emit(ActionRecord{0, "delete_file", path.string(), ActionStatus::succeeded, "Deletion verified", "", ""});
}

Result<ActionRecord> ActionEngine::list_directory(const std::filesystem::path& path) {
    if (auto result = permissions_.require(Permission::read_files, path); !result.ok()) {
        return deny("list_directory", path, result.error());
    }
    std::error_code error;
    if (!std::filesystem::is_directory(path, error) || error) {
        return fail("list_directory", path, "Target is not a readable directory");
    }
    std::string names;
    std::filesystem::directory_iterator iterator(path, error);
    if (error) {
        return fail("list_directory", path, "Could not open directory: " + error.message());
    }
    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        if (!names.empty()) names += "\n";
        names += iterator->path().filename().string();
        iterator.increment(error);
        if (error) {
            return fail("list_directory", path, "Could not enumerate directory: " + error.message());
        }
    }
    return emit(ActionRecord{0, "list_directory", path.string(), ActionStatus::succeeded, "Directory listing verified", "", names});
}

}
