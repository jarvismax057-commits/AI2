#include "personal_ai/application.h"

#include "personal_ai/language.h"
#include "personal_ai/model_catalog.h"
#include "personal_ai/resource.h"
#include "personal_ai/voice.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

namespace personal_ai {
namespace {

std::string join(const std::vector<std::string>& arguments, std::size_t start) {
    std::string result;
    for (std::size_t index = start; index < arguments.size(); ++index) {
        if (!result.empty()) result += " ";
        result += arguments[index];
    }
    return result;
}

Result<bool> parse_boolean(const std::string& value) {
    if (value == "true" || value == "1" || value == "yes") return Result<bool>::from_value(true);
    if (value == "false" || value == "0" || value == "no") return Result<bool>::from_value(false);
    return Result<bool>::from_error("Expected true or false");
}

Result<std::uint64_t> parse_id(const std::string& value) {
    try {
        std::size_t used = 0;
        const auto id = std::stoull(value, &used);
        if (used != value.size() || id == 0) return Result<std::uint64_t>::from_error("Invalid record id");
        return Result<std::uint64_t>::from_value(id);
    } catch (...) {
        return Result<std::uint64_t>::from_error("Invalid record id");
    }
}

Result<double> parse_number(const std::string& value) {
    try {
        std::size_t used = 0;
        const auto number = std::stod(value, &used);
        if (used != value.size()) return Result<double>::from_error("Invalid numeric value");
        return Result<double>::from_value(number);
    } catch (...) {
        return Result<double>::from_error("Invalid numeric value");
    }
}

Result<Permission> parse_permission(const std::string& value) {
    if (value == "read" || value == "read_files") return Result<Permission>::from_value(Permission::read_files);
    if (value == "write" || value == "write_files") return Result<Permission>::from_value(Permission::write_files);
    if (value == "delete" || value == "delete_files") return Result<Permission>::from_value(Permission::delete_files);
    return Result<Permission>::from_error("Unknown permission; use read, write, or delete");
}

Result<std::string> read_whole_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return Result<std::string>::from_error("Could not read content file");
    return Result<std::string>::from_value(std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()));
}

void print_memory(std::ostream& output, const MemoryRecord& record) {
    output << record.id << '\t' << (record.approved ? "approved" : "unapproved") << '\t'
           << record.category << '\t' << record.content << '\n';
}

void print_action(std::ostream& output, const ActionRecord& record) {
    output << record.id << '\t' << action_status_name(record.status) << '\t' << record.action << '\t'
           << record.target << '\t' << record.result << '\n';
}

void print_help(std::ostream& output) {
    output << "Commands:\n"
           << "  status\n"
           << "  identity show|set <name>\n"
           << "  personality show|set <formality|friendliness|directness|humor|energy|length|language|style> <value>\n"
           << "  model list <directory>|use <gguf>|load|unload|status|set <temperature|top-p|top-k> <value>\n"
           << "  chat <message>\n"
           << "  memory add <category> <approved:true|false> <text>\n"
           << "  memory list|search <query>|get <id>|update <id> <category> <approved> <text>|delete <id>\n"
           << "  memory export <file>|backup <file>|restore <file>\n"
           << "  permissions grant|revoke <read|write|delete> <directory>|list\n"
           << "  action read <file>|write <file> <overwrite> <text>|write-file <file> <overwrite> <content-file>\n"
           << "  action mkdir <directory>|delete <file> <confirmed>|list <directory>|history\n"
           << "  dev init <workspace>|propose <relative-file> <content-file>|diff|test|approve|rollback|reset\n"
           << "  language detect <text>|capabilities\n"
           << "  voice status|devices|listen <seconds>|speak <text>|enable|disable|set speed|set microphone|set playback|set voice|set recognition-model|set synthesis-model\n"
           << "  quit\n";
}

}

Application::Application(std::filesystem::path data_directory)
    : data_directory_(std::move(data_directory)),
      settings_store_(data_directory_ / "settings.ini"),
      memory_store_(data_directory_ / "memory.db"),
      permission_manager_(data_directory_ / "permissions.ini"),
      action_engine_(permission_manager_, data_directory_ / "actions.log"),
      model_(create_text_model()),
      conversation_(*model_) {}

Result<void> Application::initialize() {
    std::error_code error;
    std::filesystem::create_directories(data_directory_, error);
    if (error) return Result<void>::from_error("Could not create data directory: " + error.message());
    auto loaded = settings_store_.load();
    if (!loaded.ok()) return Result<void>::from_error(loaded.error());
    settings_ = loaded.get();
    if (auto result = memory_store_.open(); !result.ok()) return result;
    if (auto result = permission_manager_.load(); !result.ok()) return result;
    if (auto result = action_engine_.load_history(); !result.ok()) return result;
    return Result<void>::success();
}

Result<void> Application::save_settings() {
    return settings_store_.save(settings_);
}

Result<void> Application::ensure_model_loaded() {
    if (model_->is_loaded()) return Result<void>::success();
    if (settings_.model.model_path.empty()) {
        return Result<void>::from_error("No local model is selected; use model use <path-to.gguf>");
    }
    return model_->load(settings_.model);
}

Result<void> Application::execute(
    const std::vector<std::string>& arguments,
    std::ostream& output,
    const TokenCallback& token_callback,
    const CancelCallback& cancel_callback) {
    if (arguments.empty() || arguments[0] == "help") {
        print_help(output);
        return Result<void>::success();
    }
    const auto& command = arguments[0];
    if (command == "status") {
        output << "Identity: " << (settings_.identity.name.empty() ? "unnamed" : settings_.identity.name) << '\n'
               << "Inference backend: " << inference_backend_name() << '\n'
               << "Model loaded: " << (model_->is_loaded() ? "yes" : "no") << '\n'
               << "Configured model: " << (settings_.model.model_path.empty() ? "none" : settings_.model.model_path) << '\n'
               << "Voice enabled: " << (settings_.voice.enabled ? "yes" : "no") << '\n'
               << "Data directory: " << data_directory_.string() << '\n';
        auto resources = ResourceMonitor::snapshot();
        if (resources.ok()) {
            output << "Memory total MiB: " << resources.get().total_bytes / (1024 * 1024) << '\n'
                   << "Memory available MiB: " << resources.get().available_bytes / (1024 * 1024) << '\n';
            if (resources.get().process_used_bytes > 0) {
                output << "Process resident MiB: " << resources.get().process_used_bytes / (1024 * 1024) << '\n';
            }
        }
        return Result<void>::success();
    }
    if (command == "identity") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: identity show|set <name>");
        if (arguments[1] == "show") {
            output << (settings_.identity.name.empty() ? "unnamed" : settings_.identity.name) << '\n';
            return Result<void>::success();
        }
        if (arguments[1] == "set" && arguments.size() >= 3) {
            const auto previous = settings_;
            settings_.identity.name = join(arguments, 2);
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            output << "Identity saved\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Usage: identity show|set <name>");
    }
    if (command == "personality") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: personality show|set <key> <value>");
        if (arguments[1] == "show") {
            std::ostringstream formatted;
            formatted << std::fixed << std::setprecision(2)
                      << "formality=" << settings_.personality.formality << '\n'
                      << "friendliness=" << settings_.personality.friendliness << '\n'
                      << "directness=" << settings_.personality.directness << '\n'
                      << "humor=" << settings_.personality.humor << '\n'
                      << "energy=" << settings_.personality.conversational_energy << '\n'
                      << "language=" << settings_.personality.preferred_language << '\n'
                      << "style=" << settings_.personality.communication_style << '\n';
            output << formatted.str();
            return Result<void>::success();
        }
        if (arguments[1] == "set" && arguments.size() >= 4) {
            const auto previous = settings_;
            const auto& key = arguments[2];
            const auto value = join(arguments, 3);
            if (key == "language") settings_.personality.preferred_language = value;
            else if (key == "style") settings_.personality.communication_style = value;
            else if (key == "length") {
                if (value == "brief") settings_.personality.response_length = ResponseLength::brief;
                else if (value == "balanced") settings_.personality.response_length = ResponseLength::balanced;
                else if (value == "detailed") settings_.personality.response_length = ResponseLength::detailed;
                else return Result<void>::from_error("Length must be brief, balanced, or detailed");
            } else {
                auto number = parse_number(value);
                if (!number.ok()) return Result<void>::from_error(number.error());
                if (key == "formality") settings_.personality.formality = number.get();
                else if (key == "friendliness") settings_.personality.friendliness = number.get();
                else if (key == "directness") settings_.personality.directness = number.get();
                else if (key == "humor") settings_.personality.humor = number.get();
                else if (key == "energy") settings_.personality.conversational_energy = number.get();
                else return Result<void>::from_error("Unknown personality key");
            }
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            output << "Personality saved\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Usage: personality show|set <key> <value>");
    }
    if (command == "model") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: model list <directory>|use <gguf>|load|unload|status");
        const auto& subcommand = arguments[1];
        if (subcommand == "list" && arguments.size() >= 3) {
            auto models = ModelCatalog::discover(arguments[2]);
            if (!models.ok()) return Result<void>::from_error(models.error());
            for (const auto& model : models.get()) output << model.path.string() << '\t' << model.size_bytes << " bytes\n";
            return Result<void>::success();
        }
        if (subcommand == "use" && arguments.size() >= 3) {
            auto valid = ModelCatalog::validate_gguf(arguments[2]);
            if (!valid.ok()) return Result<void>::from_error(valid.error());
            const auto previous = settings_;
            settings_.model.model_path = arguments[2];
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            if (auto result = ensure_model_loaded(); !result.ok()) return result;
            output << "Model loaded: " << settings_.model.model_path << '\n';
            return Result<void>::success();
        }
        if (subcommand == "load") return ensure_model_loaded();
        if (subcommand == "unload") {
            if (auto result = model_->unload(); !result.ok()) return result;
            output << "Model unloaded\n";
            return Result<void>::success();
        }
        if (subcommand == "status") {
            output << "Backend: " << inference_backend_name() << '\n'
                   << "Loaded: " << (model_->is_loaded() ? "yes" : "no") << '\n'
                   << "Path: " << (settings_.model.model_path.empty() ? "none" : settings_.model.model_path) << '\n'
                   << "Temperature: " << settings_.model.temperature << '\n'
                   << "Top-p: " << settings_.model.top_p << '\n'
                   << "Top-k: " << settings_.model.top_k << '\n';
            auto languages = model_->supported_languages();
            if (languages.ok() && !languages.get().empty()) {
                output << "Model languages: ";
                for (const auto& language : languages.get()) output << language << ' ';
                output << '\n';
            }
            return Result<void>::success();
        }
        if (subcommand == "set" && arguments.size() >= 4) {
            const auto previous = settings_;
            auto value = parse_number(arguments[3]);
            if (!value.ok()) return Result<void>::from_error(value.error());
            if (arguments[2] == "temperature") settings_.model.temperature = value.get();
            else if (arguments[2] == "top-p") settings_.model.top_p = value.get();
            else if (arguments[2] == "top-k" && value.get() >= 0 && value.get() <= 10000) settings_.model.top_k = static_cast<std::uint32_t>(value.get());
            else return Result<void>::from_error("Invalid model sampling setting");
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            if (model_->is_loaded()) {
                if (auto result = model_->load(settings_.model); !result.ok()) return result;
            }
            output << "Model sampling settings saved\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Usage: model list <directory>|use <gguf>|load|unload|status|set <temperature|top-p|top-k> <value>");
    }
    if (command == "chat") {
        if (arguments.size() == 2 && arguments[1] == "clear") {
            conversation_.clear();
            output << "Conversation cleared\n";
            return Result<void>::success();
        }
        if (arguments.size() < 2) return Result<void>::from_error("Usage: chat <message>|clear");
        if (auto result = ensure_model_loaded(); !result.ok()) return result;
        auto memories = memory_store_.relevant_context(join(arguments, 1), 10);
        if (!memories.ok()) return Result<void>::from_error(memories.error());
        const TokenCallback callback = token_callback ? token_callback : TokenCallback([&output](const std::string& token) {
            output << token << std::flush;
        });
        auto response = conversation_.send(join(arguments, 1), settings_, memories.get(), callback, cancel_callback);
        if (!response.ok()) return Result<void>::from_error(response.error());
        output << '\n';
        return Result<void>::success();
    }
    if (command == "memory") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: memory add|list|search|get|update|delete|export|backup|restore");
        const auto& subcommand = arguments[1];
        if (subcommand == "add" && arguments.size() >= 5) {
            auto approved = parse_boolean(arguments[3]);
            if (!approved.ok()) return Result<void>::from_error(approved.error());
            auto record = memory_store_.add(join(arguments, 4), arguments[2], approved.get());
            if (!record.ok()) return Result<void>::from_error(record.error());
            print_memory(output, record.get());
            return Result<void>::success();
        }
        if (subcommand == "list") {
            auto records = memory_store_.list(false, 100);
            if (!records.ok()) return Result<void>::from_error(records.error());
            for (const auto& record : records.get()) print_memory(output, record);
            return Result<void>::success();
        }
        if (subcommand == "search" && arguments.size() >= 3) {
            auto records = memory_store_.search(join(arguments, 2), false, 50);
            if (!records.ok()) return Result<void>::from_error(records.error());
            for (const auto& record : records.get()) print_memory(output, record);
            return Result<void>::success();
        }
        if (subcommand == "get" && arguments.size() >= 3) {
            auto id = parse_id(arguments[2]);
            if (!id.ok()) return Result<void>::from_error(id.error());
            auto record = memory_store_.get(static_cast<std::int64_t>(id.get()));
            if (!record.ok()) return Result<void>::from_error(record.error());
            print_memory(output, record.get());
            return Result<void>::success();
        }
        if (subcommand == "update" && arguments.size() >= 6) {
            auto id = parse_id(arguments[2]);
            if (!id.ok()) return Result<void>::from_error(id.error());
            auto approved = parse_boolean(arguments[4]);
            if (!approved.ok()) return Result<void>::from_error(approved.error());
            auto record = memory_store_.update(static_cast<std::int64_t>(id.get()), join(arguments, 5), arguments[3], approved.get());
            if (!record.ok()) return Result<void>::from_error(record.error());
            print_memory(output, record.get());
            return Result<void>::success();
        }
        if (subcommand == "delete" && arguments.size() >= 3) {
            auto id = parse_id(arguments[2]);
            if (!id.ok()) return Result<void>::from_error(id.error());
            auto removed = memory_store_.remove(static_cast<std::int64_t>(id.get()));
            if (!removed.ok()) return Result<void>::from_error(removed.error());
            if (!removed.get()) return Result<void>::from_error("Memory not found");
            output << "Memory deleted\n";
            return Result<void>::success();
        }
        if (subcommand == "export" && arguments.size() >= 3) {
            if (auto result = memory_store_.export_json(arguments[2]); !result.ok()) return result;
            output << "Memory export written\n";
            return Result<void>::success();
        }
        if (subcommand == "backup" && arguments.size() >= 3) {
            if (auto result = memory_store_.backup(arguments[2]); !result.ok()) return result;
            output << "Memory backup written\n";
            return Result<void>::success();
        }
        if (subcommand == "restore" && arguments.size() >= 3) {
            if (auto result = memory_store_.restore(arguments[2]); !result.ok()) return result;
            output << "Memory backup restored and verified\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Invalid memory command");
    }
    if (command == "permissions") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: permissions grant|revoke|list");
        if (arguments[1] == "list") {
            for (const auto& rule : permission_manager_.rules()) output << permission_name(rule.permission) << '\t' << rule.root.string() << '\n';
            return Result<void>::success();
        }
        if ((arguments[1] == "grant" || arguments[1] == "revoke") && arguments.size() >= 4) {
            auto permission = parse_permission(arguments[2]);
            if (!permission.ok()) return Result<void>::from_error(permission.error());
            auto result = arguments[1] == "grant" ? permission_manager_.grant(permission.get(), arguments[3]) : permission_manager_.revoke(permission.get(), arguments[3]);
            if (!result.ok()) return result;
            output << "Permissions saved\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Invalid permissions command");
    }
    if (command == "action") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: action read|write|write-file|mkdir|delete|list|history");
        const auto& subcommand = arguments[1];
        if (subcommand == "history") {
            for (const auto& record : action_engine_.history()) print_action(output, record);
            return Result<void>::success();
        }
        if (subcommand == "read" && arguments.size() >= 3) {
            auto record = action_engine_.read_file(arguments[2]);
            if (!record.ok()) return Result<void>::from_error(record.error());
            output << record.get().data;
            if (record.get().data.empty() || record.get().data.back() != '\n') output << '\n';
            return Result<void>::success();
        }
        if ((subcommand == "write" || subcommand == "write-file") && arguments.size() >= 5) {
            auto overwrite = parse_boolean(arguments[3]);
            if (!overwrite.ok()) return Result<void>::from_error(overwrite.error());
            std::string content;
            if (subcommand == "write") content = join(arguments, 4);
            else {
                auto input = read_whole_file(arguments[4]);
                if (!input.ok()) return Result<void>::from_error(input.error());
                content = input.get();
            }
            auto record = action_engine_.write_file(arguments[2], content, overwrite.get());
            if (!record.ok()) return Result<void>::from_error(record.error());
            output << record.get().result << '\n';
            return Result<void>::success();
        }
        if (subcommand == "mkdir" && arguments.size() >= 3) {
            auto record = action_engine_.create_directory(arguments[2]);
            if (!record.ok()) return Result<void>::from_error(record.error());
            output << record.get().result << '\n';
            return Result<void>::success();
        }
        if (subcommand == "delete" && arguments.size() >= 4) {
            auto confirmed = parse_boolean(arguments[3]);
            if (!confirmed.ok()) return Result<void>::from_error(confirmed.error());
            auto record = action_engine_.delete_file(arguments[2], confirmed.get());
            if (!record.ok()) return Result<void>::from_error(record.error());
            output << record.get().result << '\n';
            return Result<void>::success();
        }
        if (subcommand == "list" && arguments.size() >= 3) {
            auto record = action_engine_.list_directory(arguments[2]);
            if (!record.ok()) return Result<void>::from_error(record.error());
            output << record.get().data << '\n';
            return Result<void>::success();
        }
        return Result<void>::from_error("Invalid action command");
    }
    if (command == "dev") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: dev init|propose|diff|approve|rollback|reset");
        const auto& subcommand = arguments[1];
        if (subcommand == "init" && arguments.size() >= 3) {
            if (development_) return Result<void>::from_error("Development workspace is already initialized");
            development_.emplace(std::filesystem::current_path(), std::filesystem::path(arguments[2]));
            if (auto result = development_->initialize(); !result.ok()) {
                development_.reset();
                return result;
            }
            output << "Isolated development workspace initialized\n";
            return Result<void>::success();
        }
        if (!development_) return Result<void>::from_error("Initialize a development workspace first");
        if (subcommand == "propose" && arguments.size() >= 4) {
            auto content = read_whole_file(arguments[3]);
            if (!content.ok()) return Result<void>::from_error(content.error());
            if (auto result = development_->propose_change(arguments[2], content.get()); !result.ok()) return result;
            output << "Proposal preserved in isolated workspace\n";
            return Result<void>::success();
        }
        if (subcommand == "test") {
            auto checks = development_->run_checks(true);
            if (!checks.ok()) return Result<void>::from_error(checks.error());
            output << checks.get();
            return Result<void>::success();
        }
        if (subcommand == "diff") {
            auto difference = development_->diff();
            if (!difference.ok()) return Result<void>::from_error(difference.error());
            output << difference.get();
            return Result<void>::success();
        }
        if (subcommand == "approve") {
            if (auto result = development_->approve(true); !result.ok()) return result;
            output << "Owner-approved changes promoted and verified\n";
            return Result<void>::success();
        }
        if (subcommand == "rollback") {
            if (auto result = development_->rollback(); !result.ok()) return result;
            output << "Promoted changes rolled back and verified\n";
            return Result<void>::success();
        }
        if (subcommand == "reset") {
            if (auto result = development_->reset_workspace(); !result.ok()) return result;
            output << "Workspace proposals reset\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Invalid development command");
    }
    if (command == "language") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: language detect <text>|capabilities");
        if (arguments[1] == "detect" && arguments.size() >= 3) {
            auto language = LanguageService::detect(join(arguments, 2));
            if (!language.ok()) return Result<void>::from_error(language.error());
            output << language.get() << '\n';
            return Result<void>::success();
        }
        if (arguments[1] == "capabilities") {
            auto backend = create_external_voice_backend(settings_.voice.recognition_model, settings_.voice.synthesis_model);
            VoiceService voice(backend, settings_.voice, settings_.personality.preferred_language);
            auto model_languages = model_->supported_languages();
            if (!model_languages.ok()) return Result<void>::from_error(model_languages.error());
            const auto capabilities = LanguageService::capabilities(model_languages.get(), voice.capabilities(), settings_.personality.preferred_language);
            if (capabilities.empty()) output << "No language capabilities advertised by installed components\n";
            for (const auto& capability : capabilities) {
                output << capability.code << "\tgeneration=" << (capability.generation ? "yes" : "no")
                       << "\trecognition=" << (capability.recognition ? "yes" : "no")
                       << "\tsynthesis=" << (capability.synthesis ? "yes" : "no") << '\n';
            }
            return Result<void>::success();
        }
        return Result<void>::from_error("Invalid language command");
    }
    if (command == "voice") {
        if (arguments.size() < 2) return Result<void>::from_error("Usage: voice status|devices|listen|speak|enable|disable|set ...");
        auto backend = create_external_voice_backend(settings_.voice.recognition_model, settings_.voice.synthesis_model);
        VoiceService voice(backend, settings_.voice, settings_.personality.preferred_language);
        if (arguments[1] == "status") {
            const auto capabilities = voice.capabilities();
            output << "Enabled: " << (settings_.voice.enabled ? "yes" : "no") << '\n'
                   << "Microphone permission: " << (settings_.privacy.microphone_enabled ? "granted" : "not granted") << '\n'
                   << "Voice speed: " << settings_.voice.speed << '\n'
                   << "Capture available: " << (capabilities.capture ? "yes" : "no") << '\n'
                   << "Playback available: " << (capabilities.playback ? "yes" : "no") << '\n'
                   << "Recognition available: " << (capabilities.recognition ? "yes" : "no") << '\n'
                   << "Synthesis available: " << (capabilities.synthesis ? "yes" : "no") << '\n'
                   << "Recognition model: " << (settings_.voice.recognition_model.empty() ? "not configured" : settings_.voice.recognition_model) << '\n'
                   << "Synthesis model: " << (settings_.voice.synthesis_model.empty() ? "not configured" : settings_.voice.synthesis_model) << '\n';
            return Result<void>::success();
        }
        if (arguments[1] == "devices") {
            auto devices = voice.discover_devices();
            if (!devices.ok()) return Result<void>::from_error(devices.error());
            for (const auto& device : devices.get()) output << device.id << '\t' << device.name << '\n';
            return Result<void>::success();
        }
        if (arguments[1] == "listen" && arguments.size() >= 3) {
            if (!settings_.voice.enabled || !settings_.privacy.microphone_enabled) return Result<void>::from_error("Microphone access is not enabled");
            auto seconds = parse_number(arguments[2]);
            if (!seconds.ok() || seconds.get() <= 0 || seconds.get() > 60) return Result<void>::from_error("Listen duration must be between 0 and 60 seconds");
            auto devices = voice.discover_devices();
            if (!devices.ok()) return Result<void>::from_error(devices.error());
            const auto selected = std::find_if(devices.get().begin(), devices.get().end(), [&](const AudioDevice& device) {
                return device.input && (settings_.voice.microphone_device.empty() || device.id == settings_.voice.microphone_device);
            });
            if (selected == devices.get().end()) return Result<void>::from_error("No matching capture device is available");
            auto transcript = voice.listen(*selected, static_cast<int>(seconds.get()));
            if (!transcript.ok()) return Result<void>::from_error(transcript.error());
            if (transcript.get().empty()) output << "No speech detected\n";
            else output << transcript.get() << '\n';
            return Result<void>::success();
        }
        if (arguments[1] == "speak" && arguments.size() >= 3) {
            if (!settings_.voice.enabled) return Result<void>::from_error("Voice output is not enabled");
            auto devices = voice.discover_devices();
            if (!devices.ok()) return Result<void>::from_error(devices.error());
            const auto selected = std::find_if(devices.get().begin(), devices.get().end(), [&](const AudioDevice& device) {
                return device.output && (settings_.voice.playback_device.empty() || device.id == settings_.voice.playback_device);
            });
            if (selected == devices.get().end()) return Result<void>::from_error("No matching playback device is available");
            if (auto result = voice.speak(join(arguments, 2), *selected); !result.ok()) return result;
            output << "Speech synthesis and playback commands completed\n";
            return Result<void>::success();
        }
        if (arguments[1] == "enable") {
            const auto previous = settings_;
            settings_.voice.enabled = true;
            settings_.privacy.microphone_enabled = true;
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            output << "Voice settings enabled; capabilities depend on installed components\n";
            return Result<void>::success();
        }
        if (arguments[1] == "disable") {
            const auto previous = settings_;
            settings_.voice.enabled = false;
            settings_.privacy.microphone_enabled = false;
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            output << "Voice and microphone access disabled\n";
            return Result<void>::success();
        }
        if (arguments[1] == "set" && arguments.size() >= 4) {
            const auto previous = settings_;
            if (arguments[2] == "speed") {
                auto speed = parse_number(arguments[3]);
                if (!speed.ok()) return Result<void>::from_error(speed.error());
                settings_.voice.speed = speed.get();
            } else if (arguments[2] == "microphone") settings_.voice.microphone_device = arguments[3];
            else if (arguments[2] == "playback") settings_.voice.playback_device = arguments[3];
            else if (arguments[2] == "voice") settings_.voice.voice_name = arguments[3];
            else if (arguments[2] == "recognition-model") settings_.voice.recognition_model = arguments[3];
            else if (arguments[2] == "synthesis-model") settings_.voice.synthesis_model = arguments[3];
            else return Result<void>::from_error("Unknown voice setting");
            if (auto result = save_settings(); !result.ok()) {
                settings_ = previous;
                return result;
            }
            output << "Voice settings saved\n";
            return Result<void>::success();
        }
        return Result<void>::from_error("Invalid voice command");
    }
    return Result<void>::from_error("Unknown command: " + command);
}

}
