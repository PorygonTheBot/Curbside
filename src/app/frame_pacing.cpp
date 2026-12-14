#include "app/frame_pacing.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <thread>

#ifdef _WIN32
#include "platform/win32.h"

#include <psapi.h>
#include <string>
#pragma comment(lib, "psapi.lib")
#else
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

int FrameClock::advance(double elapsed) {
    remainder += std::clamp(elapsed, 0., double(step) * maxSteps);
    int due = int(remainder / step);
    remainder -= due * double(step);
    return min(due, maxSteps);
}

namespace {

// Incident log: a small private append-only file, reset past 64 KiB.
//   Linux:   $XDG_STATE_HOME/curbside.log or ~/.local/state/curbside.log
//   Windows: %LOCALAPPDATA%\Curbside\curbside.log
#ifdef _WIN32
struct IncidentLog {
    HANDLE file = INVALID_HANDLE_VALUE;
    IncidentLog() {
        const wchar_t* base = _wgetenv(L"LOCALAPPDATA");
        if (!base || !*base) return;
        std::wstring dir = std::wstring(base) + L"\\Curbside";
        CreateDirectoryW(dir.c_str(), nullptr);
        // Do not follow links, matching O_NOFOLLOW on Linux.
        HANDLE h = CreateFileW((dir + L"\\curbside.log").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                               OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
        BY_HANDLE_FILE_INFORMATION info{};
        if (GetFileType(h) != FILE_TYPE_DISK || !GetFileInformationByHandle(h, &info) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || info.nNumberOfLinks != 1) {
            CloseHandle(h);
            return;
        }
        if ((uint64_t(info.nFileSizeHigh) << 32 | info.nFileSizeLow) > 65536 && !SetEndOfFile(h)) {
            CloseHandle(h);
            return;
        }
        file = h;
    }
    bool open() const { return file != INVALID_HANDLE_VALUE; }
    void write(const char* line, int n) {
        DWORD written = 0;
        SetFilePointer(file, 0, nullptr, FILE_END);
        WriteFile(file, line, DWORD(n), &written, nullptr);
    }
    ~IncidentLog() {
        if (open()) CloseHandle(file);
    }
};

// Peak resident memory in KiB.
long peakMemoryKB() {
    PROCESS_MEMORY_COUNTERS counters = {sizeof counters};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters)) return 0;
    return long(counters.PeakWorkingSetSize / 1024);
}
#elif defined(__APPLE__)
struct IncidentLog {
    int fd = -1;
    IncidentLog() {
        const char* home = std::getenv("HOME");
        if (!home) return;
        string path = string(home) + "/Library/Logs/Curbside";
        // The Logs directory exists on every account; create the app subdir.
        mkdir(path.c_str(), 0700);
        path += "/curbside.log";
        int f = ::open(path.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (f < 0) return;
        struct stat info{};
        if (fstat(f, &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1) {
            ::close(f);
            return;
        }
        if (info.st_size > 65536 && ftruncate(f, 0) != 0) {
            ::close(f);
            return;
        }
        fd = f;
    }
    bool open() const { return fd >= 0; }
    void write(const char* line, int n) {
        auto written = ::write(fd, line, n);
        (void)written;
    }
    ~IncidentLog() {
        if (fd >= 0) ::close(fd);
    }
};

// Peak resident memory in KiB.
long peakMemoryKB() {
    struct rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    // macOS reports ru_maxrss in bytes; Linux reports KiB. Without this the
    // 3 GiB watchdog limit reads as ~3 MiB and the app exits (125) on launch.
    return usage.ru_maxrss / 1024;
}
#else
struct IncidentLog {
    int fd = -1;
    IncidentLog() {
        const char* dir = std::getenv("XDG_STATE_HOME");
        const char* home = std::getenv("HOME");
        if ((!dir || !*dir) && !home) return;
        string path = dir && *dir ? string(dir) : string(home) + "/.local/state";
        path += "/curbside.log";
        int f = ::open(path.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
        if (f < 0) return;
        struct stat info{};
        if (fstat(f, &info) != 0 || !S_ISREG(info.st_mode) || info.st_uid != getuid() || info.st_nlink != 1) {
            ::close(f);
            return;
        }
        if (info.st_size > 65536 && ftruncate(f, 0) != 0) {
            ::close(f);
            return;
        }
        fd = f;
    }
    bool open() const { return fd >= 0; }
    void write(const char* line, int n) {
        auto written = ::write(fd, line, n);
        (void)written;
    }
    ~IncidentLog() {
        if (fd >= 0) ::close(fd);
    }
};

// Peak resident memory in KiB.
long peakMemoryKB() {
    struct rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return usage.ru_maxrss;
}
#endif

}  // namespace

long peakMemoryKiB() { return peakMemoryKB(); }

void FrameGuard::watch() {
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now(), report = last;
    uint64_t previous = 0;
    IncidentLog journal;
    int records = 0;
    auto note = [&](const char* event, Stage where, long memory, bool fatal = false) {
        const char* names[] = {"startup", "input", "simulation", "drawing", "swap", "gpu-wait",
                               "minimized", "shutdown"};
        char line[192];
        int n = std::snprintf(line, sizeof line, "%lld  %s  stage=%s  frame=%llu  peakMiB=%ld\n",
                              (long long)std::time(nullptr), event, names[where],
                              (unsigned long long)frames.load(), memory / 1024);
        if (n <= 0 || n >= int(sizeof line)) return;
        if (journal.open() && (records++ < 256 || fatal || done)) journal.write(line, n);
    };
    note("start", Startup, 0);
    while (!done) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        auto now = Clock::now();
        uint64_t count = frames.load();
        if (previous != count) {
            last = now;
            previous = count;
        }
        Stage where = stage.load();
        long memory = peakMemoryKB();
        if (done) break;
        bool stalled = now - last >= std::chrono::seconds(where == Startup ? 30 : 8);
        if (stalled || memory > memoryLimitKB) {
            note(stalled ? "stalled" : "memory-limit", where, memory, true);
            // Exit just this game. Cleanup through a stuck graphics driver
            // or a blocked audio server can itself hang.
            std::_Exit(stalled ? 124 : 125);
        }
        if (now - report >= std::chrono::seconds(15)) {
            note("playing", where, memory);
            report = now;
        }
    }
    note("closed", stage.load(), peakMemoryKB());
}

GLenum FrameQueue::ready() {
    GLsync& fence = pending[index];
    if (!fence) return GL_ALREADY_SIGNALED;
    GLenum result = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 2000000);
    if (result != GL_TIMEOUT_EXPIRED) {
        glDeleteSync(fence);
        fence = nullptr;
    }
    return result;
}

bool FrameQueue::submit() {
    pending[index] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    if (!pending[index]) return false;
    index ^= 1;
    return true;
}
