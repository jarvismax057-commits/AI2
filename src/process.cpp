#include "personal_ai/process.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace personal_ai {
namespace {

std::string read_path(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

#ifdef _WIN32

class TempFile {
public:
    TempFile() {
        char directory[MAX_PATH];
        const auto length = GetTempPathA(MAX_PATH, directory);
        if (length == 0 || length >= MAX_PATH) return;
        char name[MAX_PATH];
        if (GetTempFileNameA(directory, "pac", 0, name) == 0) return;
        path_ = name;
        handle_ = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    ~TempFile() {
        if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
        if (!path_.empty()) DeleteFileA(path_.c_str());
    }

    bool valid() const {
        return handle_ != INVALID_HANDLE_VALUE;
    }

    HANDLE handle() const {
        return handle_;
    }

    const std::string& path() const {
        return path_;
    }

    void close_parent() {
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
    }

private:
    HANDLE handle_ = INVALID_HANDLE_VALUE;
    std::string path_;
};

std::string quote_windows(const std::string& value) {
    std::string result = "\"";
    std::size_t backslashes = 0;
    for (const char character : value) {
        if (character == '\\') {
            ++backslashes;
        } else if (character == '\"') {
            result.append(backslashes * 2 + 1, '\\');
            result.push_back('\"');
            backslashes = 0;
        } else {
            result.append(backslashes, '\\');
            result.push_back(character);
            backslashes = 0;
        }
    }
    result.append(backslashes * 2, '\\');
    result.push_back('\"');
    return result;
}

#else

class TempFile {
public:
    TempFile() {
        char name[] = "/tmp/personal_ai_process_XXXXXX";
        const int descriptor = mkstemp(name);
        if (descriptor >= 0) {
            descriptor_ = descriptor;
            path_ = name;
        }
    }

    ~TempFile() {
        if (descriptor_ >= 0) close(descriptor_);
        if (!path_.empty()) unlink(path_.c_str());
    }

    bool valid() const {
        return descriptor_ >= 0;
    }

    int descriptor() const {
        return descriptor_;
    }

    const std::string& path() const {
        return path_;
    }

    void close_parent() {
        if (descriptor_ >= 0) {
            close(descriptor_);
            descriptor_ = -1;
        }
    }

private:
    int descriptor_ = -1;
    std::string path_;
};

bool write_descriptor(int descriptor, const std::string& content) {
    std::size_t offset = 0;
    while (offset < content.size()) {
        const auto written = write(descriptor, content.data() + offset, content.size() - offset);
        if (written <= 0) return false;
        offset += static_cast<std::size_t>(written);
    }
    return lseek(descriptor, 0, SEEK_SET) == 0;
}

#endif

}

Result<ProcessResult> ProcessRunner::run(
    const std::filesystem::path& executable,
    const std::vector<std::string>& arguments,
    const std::string& input,
    int timeout_ms,
    const std::function<bool()>& cancelled) {
    if (executable.empty()) return Result<ProcessResult>::from_error("Executable path is empty");
#ifdef _WIN32
    TempFile input_file;
    TempFile output_file;
    TempFile error_file;
    if (!input_file.valid() || !output_file.valid() || !error_file.valid()) {
        return Result<ProcessResult>::from_error("Could not create process I/O files");
    }
    DWORD written = 0;
    if (!input.empty() && !WriteFile(input_file.handle(), input.data(), static_cast<DWORD>(input.size()), &written, nullptr)) {
        return Result<ProcessResult>::from_error("Could not write process input");
    }
    SetFilePointer(input_file.handle(), 0, nullptr, FILE_BEGIN);
    SetHandleInformation(input_file.handle(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    SetHandleInformation(output_file.handle(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    SetHandleInformation(error_file.handle(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

    std::string command = quote_windows(executable.string());
    for (const auto& argument : arguments) command += " " + quote_windows(argument);
    std::vector<char> command_buffer(command.begin(), command.end());
    command_buffer.push_back('\0');
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = input_file.handle();
    startup.hStdOutput = output_file.handle();
    startup.hStdError = error_file.handle();
    PROCESS_INFORMATION process{};
    const auto application = executable.string();
    if (!CreateProcessA(application.c_str(), command_buffer.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &process)) {
        return Result<ProcessResult>::from_error("Could not create process: " + std::to_string(GetLastError()));
    }
    input_file.close_parent();
    output_file.close_parent();
    error_file.close_parent();
    const auto start = std::chrono::steady_clock::now();
    bool finished = false;
    while (!finished) {
        const auto wait = WaitForSingleObject(process.hProcess, 10);
        if (wait == WAIT_OBJECT_0) {
            finished = true;
            break;
        }
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        if ((cancelled && cancelled()) || (timeout_ms >= 0 && elapsed >= timeout_ms)) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return Result<ProcessResult>::from_error(cancelled && cancelled() ? "Process cancelled" : "Process timed out");
        }
    }
    DWORD exit_code = 1;
    GetExitCodeProcess(process.hProcess, &exit_code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    ProcessResult result;
    result.exit_code = static_cast<int>(exit_code);
    result.output = read_path(output_file.path());
    result.error = read_path(error_file.path());
    return Result<ProcessResult>::from_value(std::move(result));
#else
    TempFile input_file;
    TempFile output_file;
    TempFile error_file;
    if (!input_file.valid() || !output_file.valid() || !error_file.valid()) {
        return Result<ProcessResult>::from_error("Could not create process I/O files");
    }
    if (!write_descriptor(input_file.descriptor(), input)) {
        return Result<ProcessResult>::from_error("Could not write process input");
    }

    std::vector<std::string> storage;
    storage.push_back(executable.string());
    storage.insert(storage.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv;
    for (auto& value : storage) argv.push_back(value.data());
    argv.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0) return Result<ProcessResult>::from_error("Could not fork process");
    if (child == 0) {
        if (dup2(input_file.descriptor(), STDIN_FILENO) < 0 ||
            dup2(output_file.descriptor(), STDOUT_FILENO) < 0 ||
            dup2(error_file.descriptor(), STDERR_FILENO) < 0) {
            _exit(126);
        }
        if (input_file.descriptor() > STDERR_FILENO) close(input_file.descriptor());
        if (output_file.descriptor() > STDERR_FILENO) close(output_file.descriptor());
        if (error_file.descriptor() > STDERR_FILENO) close(error_file.descriptor());
        if (executable.has_parent_path()) execv(executable.c_str(), argv.data());
        else execvp(executable.c_str(), argv.data());
        std::fprintf(stderr, "Could not execute %s: %s\n", executable.c_str(), std::strerror(errno));
        _exit(127);
    }
    input_file.close_parent();
    output_file.close_parent();
    error_file.close_parent();

    const auto start = std::chrono::steady_clock::now();
    int status = 0;
    while (true) {
        const pid_t waited = waitpid(child, &status, WNOHANG);
        if (waited == child) break;
        if (waited < 0) {
            kill(child, SIGKILL);
            waitpid(child, &status, 0);
            return Result<ProcessResult>::from_error("Could not wait for process");
        }
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        if ((cancelled && cancelled()) || (timeout_ms >= 0 && elapsed >= timeout_ms)) {
            kill(child, SIGKILL);
            waitpid(child, &status, 0);
            return Result<ProcessResult>::from_error(cancelled && cancelled() ? "Process cancelled" : "Process timed out");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ProcessResult result;
    result.exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    result.output = read_path(output_file.path());
    result.error = read_path(error_file.path());
    return Result<ProcessResult>::from_value(std::move(result));
#endif
}

Result<std::filesystem::path> ProcessRunner::find_executable(const std::string& name) {
    if (name.empty()) return Result<std::filesystem::path>::from_error("Executable name is empty");
#ifdef _WIN32
    const auto search = [](const std::string& candidate) -> Result<std::filesystem::path> {
        char buffer[MAX_PATH];
        const auto length = SearchPathA(nullptr, candidate.c_str(), nullptr, MAX_PATH, buffer, nullptr);
        if (length == 0 || length >= MAX_PATH) return Result<std::filesystem::path>::from_error("Executable not found: " + candidate);
        return Result<std::filesystem::path>::from_value(std::filesystem::path(buffer));
    };
    auto result = search(name);
    if (!result.ok() && std::filesystem::path(name).extension().empty()) return search(name + ".exe");
    return result;
#else
    const std::filesystem::path candidate(name);
    if (candidate.has_parent_path()) {
        if (access(candidate.c_str(), X_OK) == 0) return Result<std::filesystem::path>::from_value(candidate);
        return Result<std::filesystem::path>::from_error("Executable not found: " + name);
    }
    const char* path_value = std::getenv("PATH");
    const std::string path = path_value ? path_value : "";
    std::size_t start = 0;
    while (start <= path.size()) {
        const auto end = path.find(':', start);
        const auto directory = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        const auto full = std::filesystem::path(directory.empty() ? "." : directory) / candidate;
        if (access(full.c_str(), X_OK) == 0) return Result<std::filesystem::path>::from_value(full);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return Result<std::filesystem::path>::from_error("Executable not found: " + name);
#endif
}

}
