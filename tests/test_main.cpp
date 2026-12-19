#include "personal_ai/actions.h"
#include "personal_ai/conversation.h"
#include "personal_ai/development.h"
#include "personal_ai/language.h"
#include "personal_ai/memory.h"
#include "personal_ai/model_catalog.h"
#include "personal_ai/process.h"
#include "personal_ai/resource.h"
#include "personal_ai/settings.h"
#include "personal_ai/voice.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace personal_ai;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class TempDirectory {
public:
    TempDirectory() {
        static int counter = 0;
        path_ = std::filesystem::temp_directory_path() /
            ("personal_ai_tests_" + std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++));
        std::filesystem::create_directories(path_);
    }

    ~TempDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

void write_bytes(const std::filesystem::path& path, const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

void test_settings_round_trip() {
    TempDirectory temporary;
    SettingsStore store(temporary.path() / "settings.ini");
    AppSettings settings;
    expect(settings.identity.name.empty(), "Identity must default to unnamed");
    settings.identity.name = "Owner's AI \\ test";
    settings.personality.formality = 0.25;
    settings.personality.response_length = ResponseLength::detailed;
    settings.model.context_size = 4096;
    settings.model.temperature = 0.65;
    settings.model.top_p = 0.8;
    settings.model.top_k = 12;
    settings.voice.speed = 1.25;
    settings.voice.recognition_model = "recognition.onnx";
    settings.voice.synthesis_model = "synthesis.onnx";
    settings.privacy.microphone_enabled = true;
    auto saved = store.save(settings);
    expect(saved.ok(), saved.error());
    auto loaded = store.load();
    expect(loaded.ok(), loaded.error());
    expect(loaded.get().identity.name == settings.identity.name, "Identity did not round-trip");
    expect(loaded.get().personality.response_length == ResponseLength::detailed, "Response length did not round-trip");
    expect(loaded.get().model.context_size == 4096, "Model context did not round-trip");
    expect(loaded.get().model.temperature == 0.65 && loaded.get().model.top_p == 0.8 && loaded.get().model.top_k == 12, "Sampling settings did not round-trip");
    expect(loaded.get().voice.speed == 1.25, "Voice speed did not round-trip");
    expect(loaded.get().voice.recognition_model == "recognition.onnx" && loaded.get().voice.synthesis_model == "synthesis.onnx", "Voice models did not round-trip");
    expect(loaded.get().privacy.microphone_enabled, "Privacy setting did not round-trip");

    settings.personality.formality = 2.0;
    expect(!store.save(settings).ok(), "Invalid personality values must be rejected");
}

void test_memory_crud_and_context() {
    TempDirectory temporary;
    const auto database = temporary.path() / "memory.db";
    MemoryStore store(database);
    auto opened = store.open();
    expect(opened.ok(), opened.error());
    auto first = store.add("Owner likes tea", "preferences", true);
    expect(first.ok(), first.error());
    auto second = store.add("Private unapproved note", "private", false);
    expect(second.ok(), second.error());
    auto search = store.search("tea", true);
    expect(search.ok() && search.get().size() == 1, "Approved search should return one record");
    expect(store.search("Private", true).get().empty(), "Unapproved memory leaked into approved search");
    auto updated = store.update(first.get().id, "Owner likes green tea", "preferences", true);
    expect(updated.ok(), updated.error());
    expect(updated.get().content == "Owner likes green tea", "Memory update failed");
    auto removed = store.remove(second.get().id);
    expect(removed.ok() && removed.get(), "Memory removal failed");
    expect(store.integrity_check().get() == "ok", "Database integrity check failed");

    const auto backup = temporary.path() / "backup.db";
    expect(store.backup(backup).ok(), "Backup failed");
    expect(store.add("Restore target", "test", true).ok(), "Could not add restore target");
    expect(store.restore(backup).ok(), "Restore failed");
    expect(store.search("Restore target", false).get().empty(), "Restore did not replace database contents");
    const auto exported = temporary.path() / "memory.json";
    expect(store.export_json(exported).ok(), "JSON export failed");
    expect(std::filesystem::file_size(exported) > 2, "JSON export is empty");
}

class FakeModel final : public TextModel {
public:
    Result<void> load(const ModelSettings&) override {
        loaded_ = true;
        return Result<void>::success();
    }

    Result<void> unload() override {
        loaded_ = false;
        return Result<void>::success();
    }

    bool is_loaded() const override {
        return loaded_;
    }

    Result<std::string> generate(
        const std::string& prompt,
        const TokenCallback& on_token,
        const CancelCallback& cancelled,
        std::size_t) override {
        last_prompt_ = prompt;
        if (cancelled && cancelled()) {
            return Result<std::string>::from_error("Generation cancelled");
        }
        on_token("Hello");
        on_token(" world");
        return Result<std::string>::from_value("Hello world");
    }

    std::string last_prompt_;

private:
    bool loaded_ = false;
};

void test_conversation_and_cancellation() {
    FakeModel model;
    ConversationService service(model);
    AppSettings settings;
    settings.identity.name = "Nova";
    std::vector<MemoryRecord> memories = {
        {1, "Approved fact", "facts", true, "", ""},
        {2, "Secret unapproved fact", "facts", false, "", ""},
    };
    std::string streamed;
    auto response = service.send("Tell me about Approved", settings, memories, [&streamed](const std::string& token) {
        streamed += token;
    });
    expect(response.ok(), response.error());
    expect(response.get() == "Hello world" && streamed == "Hello world", "Streaming response mismatch");
    expect(model.last_prompt_.find("Nova") != std::string::npos, "Owner identity missing from prompt");
    expect(model.last_prompt_.find("Approved fact") != std::string::npos, "Approved memory missing from prompt");
    expect(model.last_prompt_.find("Secret unapproved fact") == std::string::npos, "Unapproved memory leaked into prompt");

    bool cancelled = false;
    auto cancelled_result = service.send("Stop", settings, {}, {}, [&cancelled] { return cancelled; });
    expect(cancelled_result.ok(), cancelled_result.error());
    cancelled = true;
    cancelled_result = service.send("Stop", settings, {}, {}, [&cancelled] { return cancelled; });
    expect(!cancelled_result.ok(), "Cancellation was not honored");
}

void test_model_catalog() {
    TempDirectory temporary;
    const auto valid = temporary.path() / "valid.gguf";
    std::vector<unsigned char> header(24, 0);
    header[0] = 0x47;
    header[1] = 0x47;
    header[2] = 0x55;
    header[3] = 0x46;
    header[4] = 2;
    write_bytes(valid, header);
    const auto invalid = temporary.path() / "invalid.gguf";
    write_bytes(invalid, std::vector<unsigned char>(24, 0));
    auto validated = ModelCatalog::validate_gguf(valid);
    expect(validated.ok() && validated.get().format_version == 2, "Valid GGUF header was rejected");
    expect(!ModelCatalog::validate_gguf(invalid).ok(), "Invalid GGUF header was accepted");
    auto discovered = ModelCatalog::discover(temporary.path());
    expect(discovered.ok() && discovered.get().size() == 1, "Model discovery did not find exactly one valid model");
}

void test_actions_and_permissions() {
    TempDirectory temporary;
    const auto allowed = temporary.path() / "allowed";
    const auto outside = temporary.path() / "outside";
    std::filesystem::create_directories(allowed);
    std::filesystem::create_directories(outside);
    PermissionManager permissions(temporary.path() / "permissions.ini");
    expect(permissions.load().ok(), "Permissions load failed");
    ActionEngine engine(permissions, temporary.path() / "actions.log");
    expect(engine.load_history().ok(), "Action history load failed");

    expect(!engine.read_file(allowed / "secret.txt").ok(), "Read without permission was allowed");
    expect(engine.history().size() == 1 && engine.history().back().status == ActionStatus::denied, "Denied action was not audited");
    expect(permissions.grant(Permission::read_files, allowed).ok(), "Could not grant read permission");
    expect(permissions.grant(Permission::write_files, allowed).ok(), "Could not grant write permission");
    expect(permissions.grant(Permission::delete_files, allowed).ok(), "Could not grant delete permission");

    {
        std::ofstream output(allowed / "secret.txt");
        output << "secret";
    }
    auto read = engine.read_file(allowed / "secret.txt");
    expect(read.ok() && read.get().data == "secret", "Permitted read failed");
    auto written = engine.write_file(allowed / "note.txt", "first");
    expect(written.ok(), written.error());
    expect(!engine.write_file(allowed / "note.txt", "second", false).ok(), "Overwrite without approval was allowed");
    expect(engine.write_file(allowed / "note.txt", "second", true).ok(), "Approved overwrite failed");
    expect(!engine.write_file(outside / "escape.txt", "bad").ok(), "Path traversal outside granted root was allowed");
    expect(!engine.delete_file(allowed / "note.txt", false).ok(), "Delete without confirmation was allowed");
    expect(engine.delete_file(allowed / "note.txt", true).ok(), "Confirmed delete failed");

    PermissionManager reloaded_permissions(temporary.path() / "permissions.ini");
    expect(reloaded_permissions.load().ok(), "Could not reload permissions");
    expect(reloaded_permissions.rules().size() == 3, "Permissions did not persist");
    ActionEngine reloaded_engine(reloaded_permissions, temporary.path() / "actions.log");
    expect(reloaded_engine.load_history().ok(), "Could not reload action history");
    expect(reloaded_engine.history().size() == engine.history().size(), "Action history did not persist");
}

void test_development_workspace() {
    TempDirectory temporary;
    const auto source = temporary.path() / "source";
    const auto workspace = temporary.path() / "workspace";
    std::filesystem::create_directories(source / "src");
    {
        std::ofstream output(source / "src" / "file.txt");
        output << "original\n";
    }
    DevelopmentWorkspace development(source, workspace);
    expect(development.initialize().ok(), "Could not initialize development workspace");
    expect(!development.run_checks(false).ok(), "Workspace build ran without owner approval");
    expect(!development.propose_change("../escape.txt", "bad").ok(), "Development path traversal was allowed");
    expect(development.propose_change("src/file.txt", "modified\n").ok(), "Could not propose development change");
    expect(development.changes().size() == 1, "Development change was not recorded");
    {
        std::ifstream input(source / "src" / "file.txt");
        std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        expect(content == "original\n", "Proposal modified production source");
    }
    auto diff = development.diff();
    expect(diff.ok() && diff.get().find("+modified") != std::string::npos, "Development diff is missing changes");
    expect(!development.approve(false).ok(), "Production promotion without owner approval was allowed");
    expect(development.approve(true).ok(), "Owner-approved promotion failed");
    expect(development.is_approved(), "Development workspace was not marked approved");
    expect(development.rollback().ok(), "Development rollback failed");
    std::ifstream restored(source / "src" / "file.txt");
    std::string restored_content((std::istreambuf_iterator<char>(restored)), std::istreambuf_iterator<char>());
    expect(restored_content == "original\n", "Rollback did not restore source");
    expect(development.reset_workspace().ok(), "Could not reset development workspace");
    expect(development.changes().empty(), "Workspace reset did not clear proposals");
}

void test_process_runner() {
    auto echo = ProcessRunner::run("/bin/echo", {"hello"});
    expect(echo.ok() && echo.get().exit_code == 0 && echo.get().output == "hello\n", "Process output capture failed");
    auto input = ProcessRunner::run("/bin/cat", {}, "process input");
    expect(input.ok() && input.get().output == "process input", "Process input capture failed");
    auto cancelled = ProcessRunner::run("/bin/sleep", {"5"}, {}, 1000, [] { return true; });
    expect(!cancelled.ok(), "Process cancellation was not honored");
}

void test_voice_vad_and_capabilities() {
    std::vector<std::uint8_t> silence(1600, 0);
    expect(!VoiceActivityDetector::detect(silence), "Silence triggered voice activity");
    std::vector<std::uint8_t> loud(1600, 0);
    for (std::size_t index = 0; index + 1 < loud.size(); index += 2) {
        loud[index] = 0x10;
        loud[index + 1] = 0x27;
    }
    expect(VoiceActivityDetector::detect(loud), "Loud PCM audio did not trigger voice activity");
    ExternalVoiceBackend backend;
    const auto capabilities = backend.capabilities();
    expect(!capabilities.recognition && !capabilities.synthesis, "Missing models were reported as voice capabilities");
    expect(capabilities.voice_activity_detection, "Software VAD capability was not reported");
}

void test_language_capabilities() {
    expect(LanguageService::detect("hello what is this").get() == "en", "English heuristic detection failed");
    VoiceCapabilities voice;
    voice.recognition = true;
    voice.languages = {"en"};
    const auto capabilities = LanguageService::capabilities({"en", "fr"}, voice, "en");
    expect(capabilities.size() == 2 && capabilities[0].generation && capabilities[1].generation, "Model languages were not reported");
    expect(capabilities[0].recognition && !capabilities[1].recognition, "Voice language capabilities were overstated");
}

void test_resource_snapshot() {
    auto snapshot = ResourceMonitor::snapshot();
    expect(snapshot.ok(), snapshot.error());
    expect(snapshot.get().total_bytes > 0, "Reported memory total is zero");
    expect(snapshot.get().available_bytes <= snapshot.get().total_bytes, "Available memory exceeds total memory");
}

void test_development_checks() {
    TempDirectory temporary;
    const auto source = temporary.path() / "source";
    const auto workspace = temporary.path() / "workspace";
    std::filesystem::create_directories(source);
    {
        std::ofstream cmake(source / "CMakeLists.txt");
        cmake << "cmake_minimum_required(VERSION 3.16)\n"
              << "project(workspace_check LANGUAGES CXX)\n"
              << "add_executable(workspace_check main.cpp)\n"
              << "enable_testing()\n"
              << "add_test(NAME workspace_check COMMAND workspace_check)\n";
        std::ofstream main(source / "main.cpp");
        main << "int main() { return 0; }\n";
    }
    DevelopmentWorkspace development(source, workspace);
    expect(development.initialize().ok(), "Could not initialize checks workspace");
    auto checks = development.run_checks(true);
    expect(checks.ok(), checks.error());
}

}

int main() {
    const std::vector<std::pair<std::string, std::function<void()>>> tests = {
        {"settings_round_trip", test_settings_round_trip},
        {"memory_crud_and_context", test_memory_crud_and_context},
        {"conversation_and_cancellation", test_conversation_and_cancellation},
        {"model_catalog", test_model_catalog},
        {"actions_and_permissions", test_actions_and_permissions},
        {"development_workspace", test_development_workspace},
        {"development_checks", test_development_checks},
        {"process_runner", test_process_runner},
        {"voice_vad_and_capabilities", test_voice_vad_and_capabilities},
        {"language_capabilities", test_language_capabilities},
        {"resource_snapshot", test_resource_snapshot},
    };
    int failures = 0;
    for (const auto& test : tests) {
        try {
            test.second();
            std::cout << "PASS " << test.first << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL " << test.first << ": " << error.what() << '\n';
        }
    }
    return failures == 0 ? 0 : 1;
}
