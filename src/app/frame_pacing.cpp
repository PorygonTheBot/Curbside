#include "app/frame_pacing.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

int FrameClock::advance(double elapsed) {
    remainder += std::clamp(elapsed, 0., double(step) * maxSteps);
    int due = int(remainder / step);
    remainder -= due * double(step);
    return min(due, maxSteps);
}

int FrameGuard::openLog() {
    const char* dir = std::getenv("XDG_STATE_HOME");
    const char* home = std::getenv("HOME");
    if ((!dir || !*dir) && !home) return -1;
    string path = dir && *dir ? string(dir) : string(home) + "/.local/state";
    path += "/curbside.log";
    int fd = ::open(path.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
    if (fd < 0) return -1;
    struct stat info{};
    if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_uid != getuid() || info.st_nlink != 1) {
        ::close(fd);
        return -1;
    }
    if (info.st_size > 65536 && ftruncate(fd, 0) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

void FrameGuard::watch() {
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now(), report = last;
    uint64_t previous = 0;
    int fd = openLog(), records = 0;
    auto note = [&](const char* event, Stage where, long memory, bool fatal = false) {
        const char* names[] = {"startup", "input", "simulation", "drawing", "swap", "gpu-wait",
                               "minimized", "shutdown"};
        char line[192];
        int n = std::snprintf(line, sizeof line, "%lld  %s  stage=%s  frame=%llu  peakMiB=%ld\n",
                              (long long)std::time(nullptr), event, names[where],
                              (unsigned long long)frames.load(), memory / 1024);
        if (n <= 0 || n >= int(sizeof line)) return;
        if (fd >= 0 && (records++ < 256 || fatal || done)) {
            auto written = ::write(fd, line, n);
            (void)written;
        }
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
        struct rusage usage{};
        getrusage(RUSAGE_SELF, &usage);
        if (done) break;
        bool stalled = now - last >= std::chrono::seconds(where == Startup ? 30 : 8);
        if (stalled || usage.ru_maxrss > memoryLimitKB) {
            note(stalled ? "stalled" : "memory-limit", where, usage.ru_maxrss, true);
            // Exit just this game. Cleanup through a stuck graphics driver
            // or a blocked audio server can itself hang.
            std::_Exit(stalled ? 124 : 125);
        }
        if (now - report >= std::chrono::seconds(15)) {
            note("playing", where, usage.ru_maxrss);
            report = now;
        }
    }
    struct rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    note("closed", stage.load(), usage.ru_maxrss);
    if (fd >= 0) ::close(fd);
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
