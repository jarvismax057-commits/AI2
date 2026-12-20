#include "personal_ai/development.h"
#include "personal_ai/process.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#endif

namespace personal_ai {
namespace {

bool is_within(const std::filesystem::path& root, const std::filesystem::path& target) {
    auto root_part = root.begin();
    auto target_part = target.begin();
    for (; root_part != root.end(); ++root_part, ++target_part) {
        if (target_part == target.end() || *root_part != *target_part) {
            return false;
        }
    }
    return true;
}

Result<std::string> read_file(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error) || error) {
        return Result<std::string>::from_error("Source file is not a readable regular file");
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return Result<std::string>::from_error("Could not open source file");
    }
    return Result<std::string>::from_value(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()));
}

Result<void> write_file(const std::filesystem::path& path, const std::string& content) {
    std::error_code error;
    const bool target_exists = std::filesystem::exists(path, error);
    if (error) {
        return Result<void>::from_error("Could not inspect development target: " + error.message());
    }
    if (target_exists && std::filesystem::is_directory(path, error)) {
        return Result<void>::from_error("Development target is a directory");
    }
    if (error) {
        return Result<void>::from_error("Could not inspect development target: " + error.message());
    }
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return Result<void>::from_error("Could not create development directory: " + error.message());
        }
    }
    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << content;
        output.close();
        if (!output) {
            return Result<void>::from_error("Could not write development file");
        }
    }
#ifdef _WIN32
    if (MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) {
        const auto replace_error = std::error_code(static_cast<int>(GetLastError()), std::system_category());
        return Result<void>::from_error("Could not replace development file: " + replace_error.message());
    }
#else
    std::filesystem::rename(temporary, path, error);
    if (error) {
        return Result<void>::from_error("Could not replace development file: " + error.message());
    }
#endif
    return Result<void>::success();
}

Result<void> copy_tree(const std::filesystem::path& source, const std::filesystem::path& destination) {
    std::error_code error;
    std::filesystem::create_directories(destination, error);
    if (error) {
        return Result<void>::from_error("Could not create development workspace: " + error.message());
    }
    std::filesystem::directory_iterator iterator(source, error);
    if (error) {
        return Result<void>::from_error("Could not inspect source repository: " + error.message());
    }
    const std::filesystem::directory_iterator end;
    while (iterator != end) {
        const auto entry = *iterator;
        const auto name = entry.path().filename();
        if (name == ".git" || name == "build" || name == "cmake-build-debug" || name == "cmake-build-release") {
            iterator.increment(error);
            if (error) return Result<void>::from_error("Could not enumerate source repository");
            continue;
        }
        std::error_code entry_error;
        if (entry.is_symlink(entry_error) && !entry_error) {
            iterator.increment(error);
            if (error) return Result<void>::from_error("Could not enumerate source repository");
            continue;
        }
        if (entry.is_directory(entry_error) && !entry_error) {
            if (auto result = copy_tree(entry.path(), destination / name); !result.ok()) {
                return result;
            }
        } else if (entry.is_regular_file(entry_error) && !entry_error) {
            std::filesystem::copy_file(entry.path(), destination / name, std::filesystem::copy_options::overwrite_existing, entry_error);
            if (entry_error) {
                return Result<void>::from_error("Could not copy source file: " + entry_error.message());
            }
        }
        iterator.increment(error);
        if (error) {
            return Result<void>::from_error("Could not enumerate source repository: " + error.message());
        }
    }
    return Result<void>::success();
}

Result<bool> directory_empty(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return Result<bool>::from_value(true);
    }
    if (!std::filesystem::is_directory(path, error) || error) {
        return Result<bool>::from_error("Development workspace path is not a directory");
    }
    return Result<bool>::from_value(std::filesystem::directory_iterator(path, error) == std::filesystem::directory_iterator{});
}

std::vector<std::string> lines(const std::string& content) {
    std::vector<std::string> result;
    std::istringstream input(content);
    std::string line;
    while (std::getline(input, line)) {
        result.push_back(line);
    }
    return result;
}

}

DevelopmentWorkspace::DevelopmentWorkspace(std::filesystem::path source_root, std::filesystem::path workspace_root)
    : source_root_(std::move(source_root)), workspace_root_(std::move(workspace_root)) {}

Result<void> DevelopmentWorkspace::initialize() {
    if (initialized_) {
        return Result<void>::from_error("Development workspace is already initialized");
    }
    std::error_code error;
    if (!std::filesystem::is_directory(source_root_, error) || error) {
        return Result<void>::from_error("Source repository is not a directory");
    }
    const auto source = std::filesystem::weakly_canonical(source_root_, error);
    if (error) return Result<void>::from_error("Could not normalize source repository");
    const auto workspace = std::filesystem::weakly_canonical(workspace_root_, error);
    if (error) return Result<void>::from_error("Could not normalize development workspace");
    if (source == workspace || is_within(source, workspace) || is_within(workspace, source)) {
        return Result<void>::from_error("Development workspace must be isolated from the source repository");
    }
    auto empty = directory_empty(workspace_root_);
    if (!empty.ok()) return Result<void>::from_error(empty.error());
    if (!empty.get()) return Result<void>::from_error("Development workspace must be empty; refusing to discard existing files");
    if (auto result = copy_tree(source_root_, workspace_root_); !result.ok()) {
        return result;
    }
    source_root_ = source;
    workspace_root_ = workspace;
    initialized_ = true;
    return Result<void>::success();
}

Result<void> DevelopmentWorkspace::propose_change(const std::filesystem::path& relative_path, const std::string& modified_content) {
    if (!initialized_ || approved_) {
        return Result<void>::from_error("Development workspace is not available for proposals");
    }
    if (relative_path.is_absolute()) {
        return Result<void>::from_error("Development changes require a relative path");
    }
    const auto normalized = relative_path.lexically_normal();
    for (const auto& component : normalized) {
        if (component == "..") {
            return Result<void>::from_error("Development changes cannot leave the source repository");
        }
    }
    const auto source_file = source_root_ / normalized;
    const auto workspace_file = workspace_root_ / normalized;
    std::error_code error;
    const auto canonical_workspace = std::filesystem::weakly_canonical(workspace_file, error);
    if (error || !is_within(workspace_root_, canonical_workspace)) {
        return Result<void>::from_error("Development change path escapes the workspace");
    }
    auto original = read_file(source_file);
    if (!original.ok()) {
        return Result<void>::from_error(original.error());
    }
    if (original.get() == modified_content) {
        return Result<void>::from_error("Proposed content is identical to the source");
    }
    if (auto result = write_file(workspace_file, modified_content); !result.ok()) {
        return result;
    }
    auto existing = std::find_if(changes_.begin(), changes_.end(), [&](const DevelopmentChange& change) {
        return change.relative_path == normalized;
    });
    if (existing == changes_.end()) {
        changes_.push_back(DevelopmentChange{normalized, original.get(), modified_content});
    } else {
        existing->modified = modified_content;
    }
    return Result<void>::success();
}

const std::vector<DevelopmentChange>& DevelopmentWorkspace::changes() const {
    return changes_;
}

Result<std::string> DevelopmentWorkspace::diff() const {
    if (!initialized_) {
        return Result<std::string>::from_error("Development workspace is not initialized");
    }
    std::ostringstream output;
    for (const auto& change : changes_) {
        output << "--- a/" << change.relative_path.generic_string() << '\n';
        output << "+++ b/" << change.relative_path.generic_string() << '\n';
        const auto before = lines(change.original);
        const auto after = lines(change.modified);
        const auto count = std::max(before.size(), after.size());
        for (std::size_t index = 0; index < count; ++index) {
            if (index < before.size()) output << '-' << before[index] << '\n';
            if (index < after.size()) output << '+' << after[index] << '\n';
        }
    }
    return Result<std::string>::from_value(output.str());
}

Result<std::string> DevelopmentWorkspace::run_checks(bool owner_approved) {
    if (!owner_approved) return Result<std::string>::from_error("Running workspace builds requires explicit owner approval");
    if (!initialized_) return Result<std::string>::from_error("Development workspace is not initialized");
    const auto build = workspace_root_ / ".personal_ai_build";
    std::string transcript;
    const auto run = [&transcript](const std::filesystem::path& executable, const std::vector<std::string>& arguments) -> Result<void> {
        auto resolved = ProcessRunner::find_executable(executable.string());
        if (!resolved.ok()) return Result<void>::from_error(resolved.error());
        auto result = ProcessRunner::run(resolved.get(), arguments, {}, 300000);
        if (!result.ok()) return Result<void>::from_error(result.error());
        transcript += result.get().output;
        transcript += result.get().error;
        if (result.get().exit_code != 0) return Result<void>::from_error(transcript);
        return Result<void>::success();
    };
    if (auto result = run("cmake", {
        "-S", workspace_root_.string(), "-B", build.string(),
        "-DPERSONAL_AI_ENABLE_UI=OFF", "-DPERSONAL_AI_ENABLE_LLAMACPP=OFF", "-DCMAKE_BUILD_TYPE=Release"
    }); !result.ok()) return Result<std::string>::from_error(result.error());
    std::vector<std::string> build_arguments = {"--build", build.string(), "--parallel", "2"};
    std::vector<std::string> test_arguments = {"--test-dir", build.string(), "--output-on-failure"};
#ifdef _WIN32
    build_arguments.insert(build_arguments.end(), {"--config", "Release"});
    test_arguments.insert(test_arguments.end(), {"-C", "Release"});
#endif
    if (auto result = run("cmake", build_arguments); !result.ok()) {
        return Result<std::string>::from_error(result.error());
    }
    if (auto result = run("ctest", test_arguments); !result.ok()) {
        return Result<std::string>::from_error(result.error());
    }
    return Result<std::string>::from_value(transcript);
}

Result<void> DevelopmentWorkspace::reset_workspace() {
    if (!initialized_ || approved_) {
        return Result<void>::from_error("Workspace cannot be reset in its current state");
    }
    for (const auto& change : changes_) {
        if (auto result = write_file(workspace_root_ / change.relative_path, change.original); !result.ok()) {
            return result;
        }
    }
    changes_.clear();
    return Result<void>::success();
}

Result<void> DevelopmentWorkspace::approve(bool owner_approved) {
    if (!owner_approved) {
        return Result<void>::from_error("Production changes require explicit owner approval");
    }
    if (!initialized_ || approved_ || changes_.empty()) {
        return Result<void>::from_error("There are no approved development changes to promote");
    }
    const auto backup_root = workspace_root_ / ".personal_ai_backup";
    std::vector<std::filesystem::path> backed_up;
    const auto restore_backups = [&] {
        for (const auto& relative : backed_up) {
            std::error_code error;
            std::filesystem::copy_file(
                backup_root / relative,
                source_root_ / relative,
                std::filesystem::copy_options::overwrite_existing,
                error);
        }
    };
    for (const auto& change : changes_) {
        const auto source_file = source_root_ / change.relative_path;
        const auto backup_file = backup_root / change.relative_path;
        if (auto result = write_file(backup_file, change.original); !result.ok()) {
            restore_backups();
            return result;
        }
        backed_up.push_back(change.relative_path);
        if (auto result = write_file(source_file, change.modified); !result.ok()) {
            restore_backups();
            return result;
        }
        auto verified = read_file(source_file);
        if (!verified.ok() || verified.get() != change.modified) {
            restore_backups();
            return Result<void>::from_error("Promoted source file failed verification");
        }
    }
    approved_ = true;
    return Result<void>::success();
}

Result<void> DevelopmentWorkspace::rollback() {
    if (!approved_) {
        return Result<void>::from_error("There are no promoted changes to roll back");
    }
    const auto backup_root = workspace_root_ / ".personal_ai_backup";
    for (const auto& change : changes_) {
        auto backup = read_file(backup_root / change.relative_path);
        if (!backup.ok()) {
            return Result<void>::from_error("Rollback backup is missing: " + backup.error());
        }
        if (auto result = write_file(source_root_ / change.relative_path, backup.get()); !result.ok()) {
            return result;
        }
        auto verified = read_file(source_root_ / change.relative_path);
        if (!verified.ok() || verified.get() != backup.get()) {
            return Result<void>::from_error("Rollback verification failed");
        }
    }
    approved_ = false;
    return Result<void>::success();
}

bool DevelopmentWorkspace::is_initialized() const {
    return initialized_;
}

bool DevelopmentWorkspace::is_approved() const {
    return approved_;
}

}
