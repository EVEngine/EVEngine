#include "CrashReporter.h"

#include "common/config.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#else
#include <SDL2/SDL.h>
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#if !defined(EVENGINE_ANDROID) && !defined(EVENGINE_IOS)
#include <spawn.h>
#include <sys/socket.h>
#if defined(__APPLE__)
#include <crt_externs.h>
#include <mach-o/dyld.h>
#else
extern char** environ;
#endif
#endif
#endif
#endif

namespace eve::crash_reporter {

#if defined(__EMSCRIPTEN__)
Capture initialize(int, char**) {
    EM_ASM({ Module.eveCrashVersion = UTF8ToString($0); }, EVENGINE_VERSION);
    return Capture::Disabled;
}
std::optional<int> runHelper(int, char**) { return std::nullopt; }
#else
namespace {

#if !defined(EVENGINE_ANDROID) && !defined(EVENGINE_IOS)
constexpr char kHelper[] = "--eve-internal-crash-reporter";
#endif
constexpr char kIssueUrl[] = "https://github.com/EVEngine/EVEngine/issues/new";
constexpr int kPreviewButton = 1;

#if defined(_WIN32)
constexpr char kPlatform[] = "Windows";
HANDLE g_crashChannel = INVALID_HANDLE_VALUE;
volatile LONG g_reported = 0;

void sendCrashCode(DWORD code) {
    if (InterlockedExchange(&g_reported, 1) == 0) {
        DWORD written = 0;
        (void)WriteFile(g_crashChannel, &code, sizeof(code), &written, nullptr);
    }
}

LONG WINAPI onCrash(EXCEPTION_POINTERS* exception) {
    sendCrashCode(exception->ExceptionRecord->ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}

void onAbort(int) {
    constexpr DWORD fatalApplicationExit = 0x40000015;
    sendCrashCode(fatalApplicationExit);
}
#else
#if defined(EVENGINE_ANDROID)
constexpr char kPlatform[] = "Android";
#elif defined(EVENGINE_IOS)
constexpr char kPlatform[] = "iOS";
#elif defined(__APPLE__)
constexpr char kPlatform[] = "macOS";
#else
constexpr char kPlatform[] = "Linux";
#endif
static_assert(sizeof(sig_atomic_t) >= sizeof(int));
volatile sig_atomic_t g_crashChannel = -1;

void onCrash(int signal) {
#if defined(EVENGINE_ANDROID) || defined(EVENGINE_IOS)
    const auto count = write(g_crashChannel, &signal, sizeof(signal));
#elif defined(__APPLE__)
    const auto count = send(g_crashChannel, &signal, sizeof(signal), MSG_DONTWAIT);
#else
    const auto count = send(g_crashChannel, &signal, sizeof(signal), MSG_NOSIGNAL | MSG_DONTWAIT);
#endif
    (void)count;  // Best-effort evidence. Preserve native signal termination.
    if (raise(signal) != 0) _exit(128 + signal);
}
#endif

std::string encode(std::string_view value) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string out;
    for (const unsigned char ch : value) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.') {
            out += static_cast<char>(ch);
        } else {
            out += '%';
            out += digits[ch >> 4];
            out += digits[ch & 15];
        }
    }
    return out;
}

std::filesystem::path reportDirectory() {
    if (const char* overrideDir = std::getenv("EVE_LOG_DIR"); overrideDir && *overrideDir) {
        const std::string_view utf8(overrideDir);
        const auto directory = std::filesystem::path(std::u8string(utf8.begin(), utf8.end())) / "crash-reports";
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        return error ? std::filesystem::path{} : directory;
    }
    const std::unique_ptr<char, decltype(&SDL_free)> path(
        SDL_GetPrefPath("EVEngine", "CrashReports"), SDL_free);
    if (!path) return {};
    const std::string_view utf8(path.get());
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

void presentCrash(unsigned long code, bool saved, std::string_view version) {
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Close"},
        {0, kPreviewButton, "Preview on GitHub"},
    };
    const SDL_MessageBoxData dialog{
        SDL_MESSAGEBOX_ERROR, nullptr, "EVEngine crashed",
        saved ? "A crash report was saved locally. You can review an error summary on GitHub before submitting it."
              : "You can review an error summary on GitHub before submitting it.",
        2, buttons, nullptr};
    int selected = 0;
    if (SDL_ShowMessageBox(&dialog, &selected) != 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Crash dialog: %s", SDL_GetError());
        return;
    }
    if (selected == kPreviewButton) {
        const std::string title = std::string("EVEngine crash on ") + kPlatform;
        const std::string body = std::string("## Crash summary\n- Platform: ") + kPlatform +
                                 "\n- Engine version: " + std::string(version) + "\n- Native error code: " +
                                 std::to_string(code) + "\n\n## Steps to reproduce\n";
        const std::string url = std::string(kIssueUrl) + "?title=" + encode(title) + "&body=" + encode(body);
        if (SDL_OpenURL(url.c_str()) != 0) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot open GitHub: %s", SDL_GetError());
        }
    }
}

bool saveReport(const std::filesystem::path& directory, unsigned long code, std::string_view version) {
    if (directory.empty()) return false;
#if defined(_WIN32)
    const auto pid = GetCurrentProcessId();
#else
    const auto pid = getpid();
#endif
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
    const auto name = std::to_string(stamp) + "-" + std::to_string(pid);
    const auto temporary = directory / (name + ".tmp");
    std::ofstream file(temporary, std::ios::trunc);
    file << "{\"schema\":\"eve.native-crash/1\",\"platform\":\"" << kPlatform
         << "\",\"version\":\"" << version << "\",\"code\":" << code << "}\n";
    file.close();
    std::error_code error;
    if (file) {
        std::filesystem::rename(temporary, directory / (name + ".report"), error);
        if (!error) return true;
    }
    std::filesystem::remove(temporary, error);
    return false;
}

bool dialogsEnabled() {
    return !std::getenv("CI") && !std::getenv("EVE_NO_CRASH_DIALOG");
}

#if defined(_WIN32)
bool startCapture() {
    SECURITY_ATTRIBUTES attributes{sizeof(attributes), nullptr, TRUE};
    HANDLE reader = nullptr;
    HANDLE writer = nullptr;
    if (!CreatePipe(&reader, &writer, &attributes, 0)) return false;

    wchar_t executable[32768];
    const auto length = GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
    bool started = false;
    if (length && length < std::size(executable) && SetHandleInformation(writer, HANDLE_FLAG_INHERIT, 0)) {
        std::wstring command = L"\"" + std::wstring(executable, length) + L"\" --eve-internal-crash-reporter " +
                               std::to_wstring(reinterpret_cast<std::uintptr_t>(reader));
        SIZE_T attributeSize = 0;
        (void)InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
        std::vector<unsigned char> storage(attributeSize);
        auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (attributeSize && InitializeProcThreadAttributeList(list, 1, 0, &attributeSize)) {
            STARTUPINFOEXW startup{};
            startup.StartupInfo.cb = sizeof(startup);
            startup.lpAttributeList = list;
            PROCESS_INFORMATION process{};
            const DWORD flags = CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT;
            if (UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &reader, sizeof(reader),
                                          nullptr, nullptr) &&
                CreateProcessW(executable, command.data(), nullptr, nullptr, TRUE, flags, nullptr, nullptr,
                               &startup.StartupInfo, &process)) {
                CloseHandle(process.hThread);
                CloseHandle(process.hProcess);
                started = true;
            }
            DeleteProcThreadAttributeList(list);
        }
    }
    CloseHandle(reader);
    if (!started) {
        CloseHandle(writer);
        return false;
    }
    g_crashChannel = writer;
    SetUnhandledExceptionFilter(onCrash);
    if (std::signal(SIGABRT, onAbort) == SIG_ERR) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot install Windows abort capture");
    }
    return true;
}
#elif defined(EVENGINE_ANDROID) || defined(EVENGINE_IOS)
bool startCapture() {
    const auto directory = reportDirectory();
    if (directory.empty()) return false;
    const auto pending = directory / "pending-v1";
    int signal = 0;
    char version[128]{};
    {
        std::ifstream file(pending, std::ios::binary);
        file.getline(version, sizeof(version));
        file.read(reinterpret_cast<char*>(&signal), sizeof(signal));
        if (!file) signal = 0;
    }
    const std::string_view previousVersion(version);
    if (signal > 0 && !previousVersion.empty() &&
        previousVersion.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-_+") ==
            std::string_view::npos) {
        const bool saved = saveReport(directory, static_cast<unsigned long>(signal), previousVersion);
        if (!saved) return false;
        if (unlink(pending.c_str()) != 0) return false;
        if (dialogsEnabled()) presentCrash(static_cast<unsigned long>(signal), true, previousVersion);
    }
    const int file = open(pending.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (file < 0) return false;
    constexpr char versionLine[] = EVENGINE_VERSION "\n";
    if (write(file, versionLine, sizeof(versionLine) - 1) != sizeof(versionLine) - 1) {
        close(file);
        return false;
    }
    g_crashChannel = file;
    return true;
}
#else
std::string executablePath() {
#if defined(__APPLE__)
    uint32_t size = 0;
    (void)_NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    if (_NSGetExecutablePath(path.data(), &size) != 0) return {};
    path.resize(std::char_traits<char>::length(path.c_str()));
    return path;
#else
    std::error_code error;
    return std::filesystem::read_symlink("/proc/self/exe", error).string();
#endif
}

bool startCapture() {
    std::string executable = executablePath();
    if (executable.empty()) return false;
    int channels[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, channels) != 0) return false;
    const int reader = channels[0];
    const int writer = channels[1];
    std::string descriptor = std::to_string(reader);
    char* arguments[] = {executable.data(), const_cast<char*>(kHelper), descriptor.data(), nullptr};
    pid_t helper;
#if defined(__APPLE__)
    auto environment = *_NSGetEnviron();
    const int enabled = 1;
    const bool noBrokenPipe = setsockopt(writer, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) == 0;
#else
    auto environment = environ;
    const bool noBrokenPipe = true;  // The handler passes MSG_NOSIGNAL.
#endif
    const bool started = noBrokenPipe && fcntl(writer, F_SETFD, FD_CLOEXEC) == 0 &&
                         posix_spawn(&helper, executable.c_str(), nullptr, nullptr, arguments, environment) == 0;
    close(reader);
    if (!started) {
        close(writer);
        return false;
    }
    g_crashChannel = writer;
    return true;
}
#endif

}  // namespace

Capture initialize(int argc, char** argv) {
#if !defined(EVENGINE_ANDROID) && !defined(EVENGINE_IOS)
    if (argc > 1 && std::string_view(argv[1]) != "run") return Capture::Disabled;
#else
    (void)argc;
    (void)argv;
#endif
    if (!startCapture()) return Capture::Unavailable;
#if !defined(_WIN32)
    struct sigaction action{};
    action.sa_handler = onCrash;
    action.sa_flags = static_cast<int>(SA_RESETHAND);
    sigemptyset(&action.sa_mask);
    for (const int signal : {SIGABRT, SIGBUS, SIGFPE, SIGILL, SIGSEGV}) {
        if (sigaction(signal, &action, nullptr) != 0) return Capture::Unavailable;
    }
#endif
    return Capture::Installed;
}

std::optional<int> runHelper(int argc, char** argv) {
#if defined(EVENGINE_ANDROID) || defined(EVENGINE_IOS)
    (void)argc;
    (void)argv;
    return std::nullopt;
#else
    if (argc < 2 || std::string_view(argv[1]) != kHelper) return std::nullopt;
    if (argc != 3) return 2;
#if defined(_WIN32)
    std::uintptr_t descriptor = 0;
    DWORD code = 0;
#else
    int descriptor = -1;
    int code = 0;
#endif
    const std::string_view argument(argv[2]);
    const auto end = argument.data() + argument.size();
    const auto parsed = std::from_chars(argument.data(), end, descriptor);
    if (parsed.ec != std::errc{} || parsed.ptr != end) return 2;
    // Drain through EOF so the dialog is presented after the game exits.
    std::size_t received = 0;
    char buffer[sizeof(code)];
#if defined(_WIN32)
    const auto reader = reinterpret_cast<HANDLE>(descriptor);
    DWORD count = 0;
    while (ReadFile(reader, buffer, sizeof(buffer), &count, nullptr) && count > 0) {
#else
    for (;;) {
        const auto count = read(descriptor, buffer, sizeof(buffer));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
#endif
        const auto size = static_cast<std::size_t>(count);
        const auto copy = std::min(size, sizeof(code) - received);
        std::memcpy(reinterpret_cast<char*>(&code) + received, buffer, copy);
        received += copy;
    }
#if defined(_WIN32)
    CloseHandle(reader);
#else
    close(descriptor);
#endif
    if (received != sizeof(code) || code == 0) return 0;
    const bool saved = saveReport(reportDirectory(), static_cast<unsigned long>(code), EVENGINE_VERSION);
    if (!saved) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot save local crash report");
    if (dialogsEnabled()) presentCrash(static_cast<unsigned long>(code), saved, EVENGINE_VERSION);
    return saved ? 0 : 1;
#endif
}
#endif

}  // namespace eve::crash_reporter
