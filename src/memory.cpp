#include "personal_ai/memory.h"

#include <sqlite3.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

namespace personal_ai {
namespace {

struct StatementGuard {
    sqlite3_stmt* statement = nullptr;
    ~StatementGuard() {
        if (statement) {
            sqlite3_finalize(statement);
        }
    }
};

std::string database_error(sqlite3* database) {
    return database ? sqlite3_errmsg(database) : "SQLite database is not open";
}

Result<void> require_open(sqlite3* database) {
    if (!database) {
        return Result<void>::from_error("Memory database is not open");
    }
    return Result<void>::success();
}

Result<void> execute(sqlite3* database, const char* sql) {
    if (auto result = require_open(database); !result.ok()) {
        return result;
    }
    char* message = nullptr;
    const int status = sqlite3_exec(database, sql, nullptr, nullptr, &message);
    if (status != SQLITE_OK) {
        const std::string error = message ? message : database_error(database);
        sqlite3_free(message);
        return Result<void>::from_error(error);
    }
    return Result<void>::success();
}

Result<sqlite3_stmt*> prepare(sqlite3* database, const char* sql) {
    if (auto result = require_open(database); !result.ok()) {
        return Result<sqlite3_stmt*>::from_error(result.error());
    }
    sqlite3_stmt* statement = nullptr;
    const int status = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
    if (status != SQLITE_OK) {
        return Result<sqlite3_stmt*>::from_error(database_error(database));
    }
    return Result<sqlite3_stmt*>::from_value(statement);
}

Result<void> bind_text(sqlite3_stmt* statement, int index, const std::string& value) {
    if (sqlite3_bind_text(statement, index, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT) != SQLITE_OK) {
        return Result<void>::from_error("Could not bind SQLite text value");
    }
    return Result<void>::success();
}

std::string column_text(sqlite3_stmt* statement, int column) {
    const auto* text = sqlite3_column_text(statement, column);
    return text ? reinterpret_cast<const char*>(text) : std::string{};
}

MemoryRecord read_record(sqlite3_stmt* statement) {
    MemoryRecord record;
    record.id = sqlite3_column_int64(statement, 0);
    record.content = column_text(statement, 1);
    record.category = column_text(statement, 2);
    record.approved = sqlite3_column_int(statement, 3) != 0;
    record.created_at = column_text(statement, 4);
    record.updated_at = column_text(statement, 5);
    return record;
}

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

std::string escape_like(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size() * 2);
    for (const char character : value) {
        if (character == '\\' || character == '%' || character == '_') {
            escaped.push_back('\\');
        }
        escaped.push_back(character);
    }
    return escaped;
}

std::string json_escape(const std::string& value) {
    std::ostringstream output;
    for (const unsigned char character : value) {
        switch (character) {
        case '"':
            output << "\\\"";
            break;
        case '\\':
            output << "\\\\";
            break;
        case '\n':
            output << "\\n";
            break;
        case '\r':
            output << "\\r";
            break;
        case '\t':
            output << "\\t";
            break;
        default:
            if (character < 32) {
                output << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(character) << std::dec;
            } else {
                output << static_cast<char>(character);
            }
        }
    }
    return output.str();
}

Result<void> write_text(const std::filesystem::path& destination, const std::string& content) {
    std::error_code error;
    const auto parent = destination.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return Result<void>::from_error("Could not create export directory: " + error.message());
        }
    }
    auto temporary = destination;
    temporary += ".tmp";
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    if (!output) {
        return Result<void>::from_error("Could not write export file");
    }
    output << content;
    output.close();
    if (!output) {
        return Result<void>::from_error("Could not flush export file");
    }
    std::filesystem::rename(temporary, destination, error);
#ifdef _WIN32
    if (error) {
        std::error_code remove_error;
        std::filesystem::remove(destination, remove_error);
        if (!remove_error) std::filesystem::rename(temporary, destination, error);
    }
#endif
    if (error) {
        return Result<void>::from_error("Could not replace export file: " + error.message());
    }
    return Result<void>::success();
}

bool valid_memory_fields(const std::string& content, const std::string& category) {
    return !content.empty() && content.size() <= 1000000 && !category.empty() && category.size() <= 200;
}

}

MemoryStore::MemoryStore(std::filesystem::path database_path)
    : database_path_(std::move(database_path)) {}

MemoryStore::~MemoryStore() {
    close();
}

Result<void> MemoryStore::open() {
    if (database_) {
        return Result<void>::success();
    }
    std::error_code error;
    const auto parent = database_path_.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) {
            return Result<void>::from_error("Could not create memory database directory: " + error.message());
        }
    }

    const auto path = database_path_.string();
    const int status = sqlite3_open_v2(path.c_str(), &database_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (status != SQLITE_OK) {
        const std::string message = database_error(database_);
        close();
        return Result<void>::from_error("Could not open memory database: " + message);
    }
    sqlite3_busy_timeout(database_, 5000);
    if (auto result = execute(database_, "PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON;"); !result.ok()) {
        close();
        return result;
    }

    int version = 0;
    auto version_result = prepare(database_, "PRAGMA user_version;");
    if (!version_result.ok()) {
        close();
        return Result<void>::from_error(version_result.error());
    }
    StatementGuard version_guard{version_result.get()};
    if (sqlite3_step(version_guard.statement) != SQLITE_ROW) {
        close();
        return Result<void>::from_error("Could not read memory schema version");
    }
    version = sqlite3_column_int(version_guard.statement, 0);
    if (version > 1) {
        close();
        return Result<void>::from_error("Memory database schema is newer than this application supports");
    }

    const char* schema =
        "CREATE TABLE IF NOT EXISTS memories ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "content TEXT NOT NULL,"
        "category TEXT NOT NULL DEFAULT 'general',"
        "approved INTEGER NOT NULL DEFAULT 0,"
        "created_at TEXT NOT NULL,"
        "updated_at TEXT NOT NULL);";
    if (auto result = execute(database_, schema); !result.ok()) {
        close();
        return result;
    }
    if (version == 0) {
        if (auto result = execute(database_, "PRAGMA user_version=1;"); !result.ok()) {
            close();
            return result;
        }
    }
    return Result<void>::success();
}

void MemoryStore::close() {
    if (database_) {
        sqlite3_close_v2(database_);
        database_ = nullptr;
    }
}

bool MemoryStore::is_open() const {
    return database_ != nullptr;
}

Result<MemoryRecord> MemoryStore::add(std::string content, std::string category, bool approved) {
    if (auto result = require_open(database_); !result.ok()) {
        return Result<MemoryRecord>::from_error(result.error());
    }
    if (!valid_memory_fields(content, category)) {
        return Result<MemoryRecord>::from_error("Memory content or category is invalid");
    }
    auto statement_result = prepare(database_,
        "INSERT INTO memories(content, category, approved, created_at, updated_at) VALUES(?, ?, ?, ?, ?);");
    if (!statement_result.ok()) {
        return Result<MemoryRecord>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    const auto timestamp = utc_now();
    if (auto result = bind_text(statement.statement, 1, content); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    if (auto result = bind_text(statement.statement, 2, category); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    if (sqlite3_bind_int(statement.statement, 3, approved ? 1 : 0) != SQLITE_OK) return Result<MemoryRecord>::from_error("Could not bind memory approval");
    if (auto result = bind_text(statement.statement, 4, timestamp); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    if (auto result = bind_text(statement.statement, 5, timestamp); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    if (sqlite3_step(statement.statement) != SQLITE_DONE) {
        return Result<MemoryRecord>::from_error(database_error(database_));
    }
    return get(sqlite3_last_insert_rowid(database_));
}

Result<MemoryRecord> MemoryStore::get(std::int64_t id) const {
    if (auto result = require_open(database_); !result.ok()) {
        return Result<MemoryRecord>::from_error(result.error());
    }
    auto statement_result = prepare(database_, "SELECT id, content, category, approved, created_at, updated_at FROM memories WHERE id=?;");
    if (!statement_result.ok()) {
        return Result<MemoryRecord>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    sqlite3_bind_int64(statement.statement, 1, id);
    const int status = sqlite3_step(statement.statement);
    if (status == SQLITE_DONE) {
        return Result<MemoryRecord>::from_error("Memory not found");
    }
    if (status != SQLITE_ROW) {
        return Result<MemoryRecord>::from_error(database_error(database_));
    }
    return Result<MemoryRecord>::from_value(read_record(statement.statement));
}

Result<MemoryRecord> MemoryStore::update(std::int64_t id, std::string content, std::string category, bool approved) {
    if (auto result = require_open(database_); !result.ok()) {
        return Result<MemoryRecord>::from_error(result.error());
    }
    if (!valid_memory_fields(content, category)) {
        return Result<MemoryRecord>::from_error("Memory content or category is invalid");
    }
    auto statement_result = prepare(database_, "UPDATE memories SET content=?, category=?, approved=?, updated_at=? WHERE id=?;");
    if (!statement_result.ok()) {
        return Result<MemoryRecord>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    if (auto result = bind_text(statement.statement, 1, content); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    if (auto result = bind_text(statement.statement, 2, category); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    sqlite3_bind_int(statement.statement, 3, approved ? 1 : 0);
    if (auto result = bind_text(statement.statement, 4, utc_now()); !result.ok()) return Result<MemoryRecord>::from_error(result.error());
    sqlite3_bind_int64(statement.statement, 5, id);
    if (sqlite3_step(statement.statement) != SQLITE_DONE) {
        return Result<MemoryRecord>::from_error(database_error(database_));
    }
    if (sqlite3_changes(database_) == 0) {
        return Result<MemoryRecord>::from_error("Memory not found");
    }
    return get(id);
}

Result<bool> MemoryStore::remove(std::int64_t id) {
    if (auto result = require_open(database_); !result.ok()) {
        return Result<bool>::from_error(result.error());
    }
    auto statement_result = prepare(database_, "DELETE FROM memories WHERE id=?;");
    if (!statement_result.ok()) {
        return Result<bool>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    sqlite3_bind_int64(statement.statement, 1, id);
    if (sqlite3_step(statement.statement) != SQLITE_DONE) {
        return Result<bool>::from_error(database_error(database_));
    }
    return Result<bool>::from_value(sqlite3_changes(database_) > 0);
}

Result<std::vector<MemoryRecord>> MemoryStore::list(bool approved_only, std::size_t limit) const {
    if (auto result = require_open(database_); !result.ok()) {
        return Result<std::vector<MemoryRecord>>::from_error(result.error());
    }
    std::string sql = "SELECT id, content, category, approved, created_at, updated_at FROM memories";
    if (approved_only) {
        sql += " WHERE approved=1";
    }
    sql += " ORDER BY updated_at DESC, id DESC";
    if (limit > 0) {
        sql += " LIMIT ?";
    }
    auto statement_result = prepare(database_, sql.c_str());
    if (!statement_result.ok()) {
        return Result<std::vector<MemoryRecord>>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    if (limit > 0) {
        sqlite3_bind_int64(statement.statement, 1, static_cast<sqlite3_int64>(std::min<std::size_t>(limit, 1000000)));
    }
    std::vector<MemoryRecord> records;
    int status = SQLITE_ROW;
    while ((status = sqlite3_step(statement.statement)) == SQLITE_ROW) {
        records.push_back(read_record(statement.statement));
    }
    if (status != SQLITE_DONE) {
        return Result<std::vector<MemoryRecord>>::from_error(database_error(database_));
    }
    return Result<std::vector<MemoryRecord>>::from_value(std::move(records));
}

Result<std::vector<MemoryRecord>> MemoryStore::search(const std::string& query, bool approved_only, std::size_t limit) const {
    if (query.empty()) {
        return list(approved_only, limit);
    }
    if (auto result = require_open(database_); !result.ok()) {
        return Result<std::vector<MemoryRecord>>::from_error(result.error());
    }
    std::string sql =
        "SELECT id, content, category, approved, created_at, updated_at FROM memories WHERE ";
    if (approved_only) {
        sql += "approved=1 AND ";
    }
    sql += "(content LIKE ? ESCAPE '\\' OR category LIKE ? ESCAPE '\\') ORDER BY updated_at DESC, id DESC";
    if (limit > 0) {
        sql += " LIMIT ?";
    }
    auto statement_result = prepare(database_, sql.c_str());
    if (!statement_result.ok()) {
        return Result<std::vector<MemoryRecord>>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    const std::string pattern = "%" + escape_like(query) + "%";
    if (auto result = bind_text(statement.statement, 1, pattern); !result.ok()) return Result<std::vector<MemoryRecord>>::from_error(result.error());
    if (auto result = bind_text(statement.statement, 2, pattern); !result.ok()) return Result<std::vector<MemoryRecord>>::from_error(result.error());
    int limit_index = 3;
    if (limit > 0) {
        sqlite3_bind_int64(statement.statement, limit_index, static_cast<sqlite3_int64>(std::min<std::size_t>(limit, 1000000)));
    }
    std::vector<MemoryRecord> records;
    int status = SQLITE_ROW;
    while ((status = sqlite3_step(statement.statement)) == SQLITE_ROW) {
        records.push_back(read_record(statement.statement));
    }
    if (status != SQLITE_DONE) {
        return Result<std::vector<MemoryRecord>>::from_error(database_error(database_));
    }
    return Result<std::vector<MemoryRecord>>::from_value(std::move(records));
}

Result<std::vector<MemoryRecord>> MemoryStore::relevant_context(const std::string& query, std::size_t limit) const {
    if (limit == 0) limit = 5;
    limit = std::min<std::size_t>(limit, 20);
    if (auto result = require_open(database_); !result.ok()) {
        return Result<std::vector<MemoryRecord>>::from_error(result.error());
    }
    const std::vector<std::string> stop_words = {
        "about", "could", "have", "please", "tell", "what", "when", "where", "which", "with", "your", "the", "and", "for", "how", "can", "you"
    };
    std::vector<std::string> terms;
    std::string current;
    const auto add_term = [&](const std::string& term) {
        if (term.size() >= 3 && std::find(stop_words.begin(), stop_words.end(), term) == stop_words.end()) {
            terms.push_back(term);
        }
    };
    for (const unsigned char character : query) {
        if (character >= 0x80 || std::isalnum(character)) {
            current.push_back(character < 0x80 ? static_cast<char>(std::tolower(character)) : static_cast<char>(character));
        } else {
            if (!current.empty()) add_term(current);
            current.clear();
        }
    }
    if (!current.empty()) add_term(current);
    if (terms.empty()) return Result<std::vector<MemoryRecord>>::from_value(std::vector<MemoryRecord>{});

    std::string sql = "SELECT id, content, category, approved, created_at, updated_at FROM memories WHERE approved=1 AND (";
    for (std::size_t index = 0; index < terms.size(); ++index) {
        if (index > 0) sql += " OR ";
        sql += "(content LIKE ? ESCAPE '\\' OR category LIKE ? ESCAPE '\\')";
    }
    sql += ") ORDER BY updated_at DESC, id DESC LIMIT ?";
    auto statement_result = prepare(database_, sql.c_str());
    if (!statement_result.ok()) return Result<std::vector<MemoryRecord>>::from_error(statement_result.error());
    StatementGuard statement{statement_result.get()};
    int parameter = 1;
    for (const auto& term : terms) {
        const auto pattern = "%" + escape_like(term) + "%";
        if (auto result = bind_text(statement.statement, parameter++, pattern); !result.ok()) return Result<std::vector<MemoryRecord>>::from_error(result.error());
        if (auto result = bind_text(statement.statement, parameter++, pattern); !result.ok()) return Result<std::vector<MemoryRecord>>::from_error(result.error());
    }
    sqlite3_bind_int64(statement.statement, parameter, static_cast<sqlite3_int64>(limit));
    std::vector<MemoryRecord> records;
    int status = SQLITE_ROW;
    while ((status = sqlite3_step(statement.statement)) == SQLITE_ROW) records.push_back(read_record(statement.statement));
    if (status != SQLITE_DONE) return Result<std::vector<MemoryRecord>>::from_error(database_error(database_));
    return Result<std::vector<MemoryRecord>>::from_value(std::move(records));
}

Result<void> MemoryStore::export_json(const std::filesystem::path& destination) const {
    auto records_result = list(false, 0);
    if (!records_result.ok()) {
        return Result<void>::from_error(records_result.error());
    }
    std::ostringstream output;
    output << "[\n";
    const auto& records = records_result.get();
    for (std::size_t index = 0; index < records.size(); ++index) {
        const auto& record = records[index];
        output << "  {\"id\":" << record.id
               << ",\"content\":\"" << json_escape(record.content) << "\""
               << ",\"category\":\"" << json_escape(record.category) << "\""
               << ",\"approved\":" << (record.approved ? "true" : "false")
               << ",\"created_at\":\"" << json_escape(record.created_at) << "\""
               << ",\"updated_at\":\"" << json_escape(record.updated_at) << "\"}\n";
        if (index + 1 < records.size()) {
            output << ",";
        }
        output << "\n";
    }
    output << "]\n";
    return write_text(destination, output.str());
}

Result<void> MemoryStore::backup(const std::filesystem::path& destination) const {
    if (auto result = require_open(database_); !result.ok()) {
        return result;
    }
    if (destination == database_path_) {
        return Result<void>::from_error("Backup destination must differ from the active database");
    }
    std::error_code error;
    const auto parent = destination.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, error);
        if (error) return Result<void>::from_error("Could not create backup directory: " + error.message());
    }
    sqlite3* target = nullptr;
    const auto path = destination.string();
    if (sqlite3_open_v2(path.c_str(), &target, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        const std::string message = database_error(target);
        if (target) sqlite3_close_v2(target);
        return Result<void>::from_error("Could not open backup database: " + message);
    }
    sqlite3_backup* backup = sqlite3_backup_init(target, "main", database_, "main");
    if (!backup) {
        const std::string message = database_error(target);
        sqlite3_close_v2(target);
        return Result<void>::from_error("Could not initialize backup: " + message);
    }
    const int step_status = sqlite3_backup_step(backup, -1);
    const int finish_status = sqlite3_backup_finish(backup);
    sqlite3_close_v2(target);
    if (step_status != SQLITE_DONE || finish_status != SQLITE_OK) {
        return Result<void>::from_error("SQLite backup did not complete");
    }
    return Result<void>::success();
}

Result<void> MemoryStore::restore(const std::filesystem::path& source) {
    if (auto result = require_open(database_); !result.ok()) {
        return result;
    }
    if (source == database_path_) {
        return Result<void>::from_error("Restore source must differ from the active database");
    }
    sqlite3* source_database = nullptr;
    const auto path = source.string();
    if (sqlite3_open_v2(path.c_str(), &source_database, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        const std::string message = database_error(source_database);
        if (source_database) sqlite3_close_v2(source_database);
        return Result<void>::from_error("Could not open restore source: " + message);
    }
    sqlite3_backup* backup = sqlite3_backup_init(database_, "main", source_database, "main");
    if (!backup) {
        const std::string message = database_error(database_);
        sqlite3_close_v2(source_database);
        return Result<void>::from_error("Could not initialize restore: " + message);
    }
    const int step_status = sqlite3_backup_step(backup, -1);
    const int finish_status = sqlite3_backup_finish(backup);
    sqlite3_close_v2(source_database);
    if (step_status != SQLITE_DONE || finish_status != SQLITE_OK) {
        return Result<void>::from_error("SQLite restore did not complete");
    }
    auto integrity = integrity_check();
    if (!integrity.ok() || integrity.get() != "ok") {
        return Result<void>::from_error("Restored database failed its integrity check");
    }
    return Result<void>::success();
}

Result<std::string> MemoryStore::integrity_check() const {
    if (auto result = require_open(database_); !result.ok()) {
        return Result<std::string>::from_error(result.error());
    }
    auto statement_result = prepare(database_, "PRAGMA integrity_check;");
    if (!statement_result.ok()) {
        return Result<std::string>::from_error(statement_result.error());
    }
    StatementGuard statement{statement_result.get()};
    std::string result;
    int status = SQLITE_ROW;
    while ((status = sqlite3_step(statement.statement)) == SQLITE_ROW) {
        if (!result.empty()) result += "; ";
        result += column_text(statement.statement, 0);
    }
    if (status != SQLITE_DONE) {
        return Result<std::string>::from_error(database_error(database_));
    }
    return Result<std::string>::from_value(result);
}

}
