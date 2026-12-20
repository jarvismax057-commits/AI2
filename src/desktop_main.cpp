#include "personal_ai/application.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Display.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Group.H>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <functional>
#include <future>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using UiCallback = std::function<void()>;

void run_ui_callback(void* data) {
    auto* callback = static_cast<UiCallback*>(data);
    (*callback)();
    delete callback;
}

void post_to_ui(UiCallback callback) {
    Fl::awake(run_ui_callback, new UiCallback(std::move(callback)));
}

personal_ai::Result<std::vector<std::string>> parse_command(const std::string& line) {
    std::vector<std::string> arguments;
    std::string current;
    char quote = 0;
    for (const char character : line) {
        if (quote != 0) {
            if (character == quote) quote = 0;
            else current.push_back(character);
        } else if (character == '\"' || character == '\'') {
            quote = character;
        } else if (std::isspace(static_cast<unsigned char>(character))) {
            if (!current.empty()) {
                arguments.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(character);
        }
    }
    if (quote != 0) return personal_ai::Result<std::vector<std::string>>::from_error("Unclosed quote");
    if (!current.empty()) arguments.push_back(current);
    return personal_ai::Result<std::vector<std::string>>::from_value(std::move(arguments));
}

class Desktop {
public:
    Desktop()
        : application_(personal_ai::default_data_directory()),
          window_(100, 100, 1000, 700, "Personal AI - private local assistant"),
          chat_buffer_(new Fl_Text_Buffer),
          console_buffer_(new Fl_Text_Buffer),
          model_status_buffer_(new Fl_Text_Buffer) {
        if (auto result = application_.initialize(); !result.ok()) initialization_error_ = result.error();
        build_ui();
        refresh_status();
        refresh_model_status();
    }

    ~Desktop() {
        cancel_requested_.store(true);
        if (worker_.valid()) worker_.wait();
    }

    void show(int argc, char** argv) {
        window_.show(argc, argv);
    }

private:
    void build_ui() {
        auto* tabs = new Fl_Tabs(0, 0, 1000, 700);
        auto* chat_tab = new Fl_Group(0, 25, 1000, 675, "Chat");
        chat_display_ = new Fl_Text_Display(10, 35, 980, 535);
        chat_display_->buffer(chat_buffer_);
        chat_input_ = new Fl_Input(10, 585, 650, 30);
        auto* new_chat = new Fl_Button(665, 585, 90, 30, "New chat");
        auto* send = new Fl_Button(765, 585, 80, 30, "Send");
        auto* cancel = new Fl_Button(855, 585, 95, 30, "Cancel");
        status_ = new Fl_Box(10, 625, 980, 25);
        status_->align(FL_ALIGN_LEFT);
        status_->label(initialization_error_.empty() ? "Ready" : initialization_error_.c_str());
        details_ = new Fl_Box(10, 655, 980, 25);
        details_->align(FL_ALIGN_LEFT);
        new_chat->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->new_chat(); }, this);
        send->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->send_chat(); }, this);
        cancel->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->cancel_chat(); }, this);
        chat_input_->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->send_chat(); }, this);
        chat_input_->when(FL_WHEN_ENTER_KEY);
        chat_tab->end();

        auto* console_tab = new Fl_Group(0, 25, 1000, 675, "Console");
        console_display_ = new Fl_Text_Display(10, 35, 980, 535);
        console_display_->buffer(console_buffer_);
        console_input_ = new Fl_Input(10, 585, 850, 30);
        auto* run = new Fl_Button(870, 585, 120, 30, "Run command");
        run->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->run_console(); }, this);
        console_input_->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->run_console(); }, this);
        console_input_->when(FL_WHEN_ENTER_KEY);
        console_tab->end();

        auto* model_tab = new Fl_Group(0, 25, 1000, 675, "Models");
        model_path_input_ = new Fl_Input(10, 35, 700, 30, "Model GGUF");
        auto* load_model = new Fl_Button(720, 35, 120, 30, "Load model");
        auto* unload_model = new Fl_Button(850, 35, 140, 30, "Unload model");
        model_status_display_ = new Fl_Text_Display(10, 80, 980, 570);
        model_status_display_->buffer(model_status_buffer_);
        load_model->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->load_model(); }, this);
        unload_model->callback([](Fl_Widget*, void* data) { static_cast<Desktop*>(data)->unload_model(); }, this);
        model_tab->end();
        tabs->end();
        window_.end();
    }

    void refresh_model_status() {
        std::ostringstream output;
        auto result = application_.execute({"model", "status"}, output);
        model_status_buffer_->text(result.ok() ? output.str().c_str() : result.error().c_str());
        model_status_display_->redraw();
    }

    void load_model() {
        if (generating_.load()) return;
        const std::string path = model_path_input_->value();
        if (path.empty()) return;
        std::ostringstream output;
        auto result = application_.execute({"model", "use", path}, output);
        refresh_model_status();
        refresh_status();
        model_status_buffer_->append(output.str().c_str());
        if (!result.ok()) model_status_buffer_->append(("Error: " + result.error() + "\n").c_str());
        model_status_display_->redraw();
    }

    void unload_model() {
        if (generating_.load()) return;
        std::ostringstream output;
        auto result = application_.execute({"model", "unload"}, output);
        refresh_model_status();
        refresh_status();
        model_status_buffer_->append(output.str().c_str());
        if (!result.ok()) model_status_buffer_->append(("Error: " + result.error() + "\n").c_str());
        model_status_display_->redraw();
    }

    void refresh_status() {
        if (generating_.load()) return;
        std::ostringstream output;
        auto result = application_.execute({"status"}, output);
        status_text_ = result.ok() ? output.str() : result.error();
        std::replace(status_text_.begin(), status_text_.end(), '\n', ' ');
        details_->label(status_text_.c_str());
        details_->redraw();
    }

    void new_chat() {
        if (generating_.load()) return;
        std::ostringstream output;
        if (auto result = application_.execute({"chat", "clear"}, output); !result.ok()) {
            status_text_ = result.error();
            status_->label(status_text_.c_str());
            status_->redraw();
            return;
        }
        chat_buffer_->remove(0, chat_buffer_->length());
        chat_input_->value("");
        status_->label("Ready");
        status_->redraw();
        chat_display_->redraw();
        refresh_status();
    }

    void send_chat() {
        if (generating_.load()) return;
        if (worker_.valid()) worker_.wait();
        const std::string text = chat_input_->value();
        if (text.empty()) return;
        generating_.store(true);
        cancel_requested_.store(false);
        status_->label("Generating...");
        status_->redraw();
        worker_ = std::async(std::launch::async, [this, text] {
            std::ostringstream output;
            const std::vector<std::string> arguments = {"chat", text};
            auto result = application_.execute(
                arguments,
                output,
                [this](const std::string& token) {
                    post_to_ui([this, token] {
                        chat_buffer_->append(token.c_str());
                        chat_display_->redraw();
                    });
                },
                [this] { return cancel_requested_.load(); });
            const auto error = result.ok() ? std::string{} : result.error();
            post_to_ui([this, error] {
                generating_.store(false);
                status_->label(error.empty() ? "Ready" : "Generation failed");
                status_->redraw();
                if (!error.empty()) chat_buffer_->append(("\nError: " + error + "\n").c_str());
                chat_display_->redraw();
            });
        });
    }

    void cancel_chat() {
        if (!generating_.load()) return;
        cancel_requested_.store(true);
        status_->label("Cancelling...");
        status_->redraw();
    }

    void run_console() {
        if (generating_.load()) return;
        auto arguments = parse_command(console_input_->value());
        if (!arguments.ok()) {
            console_buffer_->append(("Error: " + arguments.error() + "\n").c_str());
            return;
        }
        if (arguments.get().empty()) return;
        std::ostringstream output;
        auto result = application_.execute(arguments.get(), output);
        console_buffer_->append(output.str().c_str());
        if (!result.ok()) console_buffer_->append(("Error: " + result.error() + "\n").c_str());
        console_display_->redraw();
        console_input_->value("");
        refresh_status();
    }

    personal_ai::Application application_;
    Fl_Double_Window window_;
    Fl_Text_Buffer* chat_buffer_ = nullptr;
    Fl_Text_Buffer* console_buffer_ = nullptr;
    Fl_Text_Buffer* model_status_buffer_ = nullptr;
    Fl_Input* model_path_input_ = nullptr;
    Fl_Text_Display* model_status_display_ = nullptr;
    Fl_Text_Display* chat_display_ = nullptr;
    Fl_Text_Display* console_display_ = nullptr;
    Fl_Input* chat_input_ = nullptr;
    Fl_Input* console_input_ = nullptr;
    Fl_Box* status_ = nullptr;
    Fl_Box* details_ = nullptr;
    std::string status_text_;
    std::atomic_bool generating_{false};
    std::atomic_bool cancel_requested_{false};
    std::future<void> worker_;
    std::string initialization_error_;
};

}

int main(int argc, char** argv) {
    Desktop desktop;
    desktop.show(argc, argv);
    return Fl::run();
}
