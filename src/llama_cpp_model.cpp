#include "personal_ai/llama_cpp_model.h"

#include "personal_ai/model_catalog.h"

#include <llama.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

namespace personal_ai {
namespace {

bool abort_requested(void* data) {
    auto* callback = static_cast<CancelCallback*>(data);
    return callback && (*callback)();
}

struct BatchGuard {
    llama_batch_ext* batch = nullptr;
    ~BatchGuard() {
        if (batch) {
            llama_batch_ext_free(batch);
        }
    }
};

struct AbortGuard {
    llama_context* context = nullptr;
    CancelCallback* callback = nullptr;

    AbortGuard(llama_context* context, CancelCallback* callback)
        : context(context), callback(callback) {
        if (context) {
            llama_set_abort_callback(context, &abort_requested, callback);
        }
    }

    ~AbortGuard() {
        if (context) {
            llama_set_abort_callback(context, nullptr, nullptr);
        }
    }
};

}

struct LlamaCppModel::Impl {
    Result<void> create_context() {
        if (!model) {
            return Result<void>::from_error("No llama.cpp model is loaded");
        }
        auto params = llama_context_default_params();
        params.n_ctx = context_size;
        params.n_batch = batch_capacity;
        params.n_ubatch = batch_capacity;
        params.n_seq_max = 1;
        params.n_threads = threads;
        params.n_threads_batch = threads;
        context = llama_init_from_model(model, params);
        if (!context) {
            return Result<void>::from_error("llama.cpp could not create an inference context");
        }
        next_position = 0;
        logits_index = -1;
        return Result<void>::success();
    }

    void unload_locked() {
        if (context) {
            llama_free(context);
            context = nullptr;
        }
        if (model) {
            llama_model_free(model);
            model = nullptr;
        }
        vocab = nullptr;
        next_position = 0;
        logits_index = -1;
    }

    Result<void> reset_context() {
        if (context) {
            llama_free(context);
            context = nullptr;
        }
        return create_context();
    }

    Result<void> decode_tokens(const std::vector<llama_token>& tokens, bool output_logits) {
        if (tokens.empty()) {
            return Result<void>::success();
        }
        if (tokens.size() > batch_capacity || next_position < 0 ||
            static_cast<std::size_t>(next_position) + tokens.size() > context_size) {
            return Result<void>::from_error("Token batch exceeds the model context or batch capacity");
        }
        BatchGuard batch{llama_batch_ext_init(context)};
        if (!batch.batch) {
            return Result<void>::from_error("Could not allocate llama.cpp batch");
        }
        for (std::size_t index = 0; index < tokens.size(); ++index) {
            const auto batch_index = llama_batch_ext_add_token(batch.batch, 0, tokens[index]);
            if (batch_index < 0) {
                return Result<void>::from_error("llama.cpp rejected a prompt token");
            }
            llama_pos position = next_position + static_cast<llama_pos>(index);
            if (!llama_batch_ext_set_pos(batch.batch, batch_index, &position)) {
                return Result<void>::from_error("Could not set llama.cpp token position");
            }
            if (output_logits && index + 1 == tokens.size()) {
                if (!llama_batch_ext_set_output_logits(batch.batch, batch_index, true)) {
                    return Result<void>::from_error("Could not request llama.cpp output logits");
                }
                logits_index = batch_index;
            }
        }
        const int status = llama_process(context, LLAMA_PROCESS_TYPE_DECODE, batch.batch);
        if (status == 2) {
            return Result<void>::from_error("Generation cancelled");
        }
        if (status != 0) {
            return Result<void>::from_error("llama.cpp decoder failed with status " + std::to_string(status));
        }
        next_position += static_cast<int32_t>(tokens.size());
        return Result<void>::success();
    }

    Result<llama_token> next_token() {
        const float* logits = llama_get_logits_ith(context, logits_index);
        if (!logits || !vocab) {
            return Result<llama_token>::from_error("llama.cpp did not produce output logits");
        }
        const auto count = llama_vocab_n_tokens(vocab);
        llama_token best = -1;
        float best_logit = -std::numeric_limits<float>::infinity();
        for (llama_token token = 0; token < count; ++token) {
            if (llama_vocab_is_control(vocab, token)) {
                continue;
            }
            if (logits[token] > best_logit) {
                best_logit = logits[token];
                best = token;
            }
        }
        if (best < 0) {
            return Result<llama_token>::from_error("llama.cpp vocabulary has no selectable tokens");
        }
        return Result<llama_token>::from_value(best);
    }

    Result<std::string> token_piece(llama_token token) {
        char buffer[256];
        const auto length = llama_token_to_piece(vocab, token, buffer, static_cast<int32_t>(sizeof(buffer)), 0, false);
        if (length < 0) {
            return Result<std::string>::from_error("Could not decode llama.cpp token");
        }
        return Result<std::string>::from_value(std::string(buffer, static_cast<std::size_t>(length)));
    }

    Result<void> load(const ModelSettings& settings) {
        std::lock_guard<std::mutex> lock(mutex);
        auto validation = ModelCatalog::validate_gguf(settings.model_path);
        if (!validation.ok()) {
            return Result<void>::from_error(validation.error());
        }
        static std::once_flag backend_once;
        std::call_once(backend_once, [] { llama_backend_init(); });
        unload_locked();
        this->settings = settings;
        context_size = settings.context_size;
        const auto hardware_threads = std::thread::hardware_concurrency();
        threads = settings.threads == 0 ? static_cast<int32_t>(std::max(1u, std::min(64u, hardware_threads))) : static_cast<int32_t>(settings.threads);
        batch_capacity = std::max(1u, std::min(512u, context_size));
        auto params = llama_model_default_params();
        params.n_gpu_layers = settings.use_gpu ? -1 : 0;
        model = llama_model_load_from_file(settings.model_path.c_str(), params);
        if (!model) {
            return Result<void>::from_error("llama.cpp could not load the GGUF model; check compatibility and available memory");
        }
        vocab = llama_model_get_vocab(model);
        if (!vocab) {
            unload_locked();
            return Result<void>::from_error("GGUF model has no usable vocabulary");
        }
        if (auto result = create_context(); !result.ok()) {
            unload_locked();
            return result;
        }
        return Result<void>::success();
    }

    Result<void> unload() {
        std::lock_guard<std::mutex> lock(mutex);
        unload_locked();
        return Result<void>::success();
    }

    bool loaded() const {
        std::lock_guard<std::mutex> lock(mutex);
        return model && context;
    }

    Result<std::string> generate(
        const std::string& prompt,
        const TokenCallback& on_token,
        const CancelCallback& cancelled,
        std::size_t max_tokens) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!model || !context || !vocab) {
            return Result<std::string>::from_error("No loaded local model is available");
        }
        if (max_tokens == 0) {
            return Result<std::string>::from_error("max_tokens must be positive");
        }
        if (cancelled && cancelled()) {
            return Result<std::string>::from_error("Generation cancelled");
        }
        CancelCallback cancel = cancelled ? cancelled : CancelCallback([] { return false; });
        AbortGuard abort_guard(context, &cancel);
        if (auto result = reset_context(); !result.ok()) {
            return Result<std::string>::from_error(result.error());
        }
        if (prompt.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max())) {
            return Result<std::string>::from_error("Prompt is too large to tokenize");
        }
        const auto* vocabulary = vocab;
        const auto text_size = static_cast<int32_t>(prompt.size());
        const auto sizing = llama_tokenize(vocabulary, prompt.data(), text_size, nullptr, 0, true, false);
        if (sizing == std::numeric_limits<int32_t>::min()) {
            return Result<std::string>::from_error("Prompt token count overflow");
        }
        auto capacity = sizing < 0 ? -static_cast<std::int64_t>(sizing) : std::max<int32_t>(1, sizing);
        if (capacity <= 0 || capacity > std::numeric_limits<int32_t>::max()) {
            return Result<std::string>::from_error("Could not determine prompt token count");
        }
        std::vector<llama_token> tokens;
        bool tokenized = false;
        for (int attempt = 0; attempt < 3; ++attempt) {
            tokens.resize(static_cast<std::size_t>(capacity));
            const auto token_count = llama_tokenize(vocabulary, prompt.data(), text_size, tokens.data(), capacity, true, false);
            if (token_count >= 0) {
                tokens.resize(static_cast<std::size_t>(token_count));
                tokenized = true;
                break;
            }
            if (token_count == std::numeric_limits<int32_t>::min()) {
                return Result<std::string>::from_error("Prompt token count overflow");
            }
            const auto needed = -static_cast<std::int64_t>(token_count);
            if (needed <= 0 || needed > std::numeric_limits<int32_t>::max()) {
                return Result<std::string>::from_error("Could not tokenize prompt");
            }
            capacity = needed;
        }
        if (!tokenized) {
            return Result<std::string>::from_error("Could not tokenize prompt");
        }
        if (tokens.empty()) {
            return Result<std::string>::from_error("Prompt produced no tokens");
        }

        const std::size_t generation_limit = std::max<std::size_t>(1, std::min(max_tokens, static_cast<std::size_t>(context_size / 2)));
        const std::size_t prompt_limit = context_size > generation_limit + 1 ? context_size - generation_limit - 1 : 1;
        if (tokens.size() > prompt_limit) {
            tokens = std::vector<llama_token>(tokens.end() - static_cast<std::ptrdiff_t>(prompt_limit), tokens.end());
        }
        for (std::size_t offset = 0; offset < tokens.size();) {
            const auto count = std::min<std::size_t>(batch_capacity, tokens.size() - offset);
            std::vector<llama_token> chunk(tokens.begin() + static_cast<std::ptrdiff_t>(offset), tokens.begin() + static_cast<std::ptrdiff_t>(offset + count));
            const bool output = offset + count == tokens.size();
            if (auto result = decode_tokens(chunk, output); !result.ok()) {
                return Result<std::string>::from_error(result.error());
            }
            offset += count;
        }

        const TokenCallback token_callback = on_token ? on_token : TokenCallback([](const std::string&) {});
        std::string output;
        for (std::size_t generated = 0; generated < generation_limit; ++generated) {
            if (cancel()) {
                return Result<std::string>::from_error("Generation cancelled");
            }
            auto token = next_token();
            if (!token.ok()) {
                return Result<std::string>::from_error(token.error());
            }
            if (llama_vocab_is_eog(vocabulary, token.get())) {
                break;
            }
            auto piece = token_piece(token.get());
            if (!piece.ok()) {
                return Result<std::string>::from_error(piece.error());
            }
            output += piece.get();
            token_callback(piece.get());
            if (generated + 1 >= generation_limit) {
                break;
            }
            if (auto result = decode_tokens(std::vector<llama_token>{token.get()}, true); !result.ok()) {
                return Result<std::string>::from_error(result.error());
            }
        }
        return Result<std::string>::from_value(std::move(output));
    }

    ModelSettings settings;
    llama_model* model = nullptr;
    llama_context* context = nullptr;
    const llama_vocab* vocab = nullptr;
    std::uint32_t context_size = 2048;
    std::uint32_t batch_capacity = 512;
    int32_t threads = 1;
    int32_t next_position = 0;
    int32_t logits_index = -1;
    mutable std::mutex mutex;
};

LlamaCppModel::LlamaCppModel()
    : impl_(std::make_unique<Impl>()) {}

LlamaCppModel::~LlamaCppModel() = default;

Result<void> LlamaCppModel::load(const ModelSettings& settings) {
    return impl_->load(settings);
}

Result<void> LlamaCppModel::unload() {
    return impl_->unload();
}

bool LlamaCppModel::is_loaded() const {
    return impl_->loaded();
}

Result<std::string> LlamaCppModel::generate(
    const std::string& prompt,
    const TokenCallback& on_token,
    const CancelCallback& cancelled,
    std::size_t max_tokens) {
    return impl_->generate(prompt, on_token, cancelled, max_tokens);
}

}
