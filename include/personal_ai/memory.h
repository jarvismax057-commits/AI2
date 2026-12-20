#pragma once

#include "personal_ai/result.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct sqlite3;

namespace personal_ai {

struct MemoryRecord {
    std::int64_t id = 0;
    std::string content;
    std::string category = "general";
    bool approved = false;
    std::string created_at;
    std::string updated_at;
};

class MemoryStore {
public:
    explicit MemoryStore(std::filesystem::path database_path);
    ~MemoryStore();

    MemoryStore(const MemoryStore&) = delete;
    MemoryStore& operator=(const MemoryStore&) = delete;

    Result<void> open();
    void close();
    bool is_open() const;

    Result<MemoryRecord> add(std::string content, std::string category, bool approved);
    Result<MemoryRecord> get(std::int64_t id) const;
    Result<MemoryRecord> update(std::int64_t id, std::string content, std::string category, bool approved);
    Result<bool> remove(std::int64_t id);
    Result<std::vector<MemoryRecord>> list(bool approved_only = false, std::size_t limit = 100) const;
    Result<std::vector<MemoryRecord>> search(const std::string& query, bool approved_only = true, std::size_t limit = 20) const;
    Result<std::vector<MemoryRecord>> relevant_context(const std::string& query, std::size_t limit = 5) const;

    Result<void> export_json(const std::filesystem::path& destination) const;
    Result<void> backup(const std::filesystem::path& destination) const;
    Result<void> restore(const std::filesystem::path& source);
    Result<std::string> integrity_check() const;

private:
    std::filesystem::path database_path_;
    sqlite3* database_ = nullptr;
};

}
