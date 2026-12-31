#pragma once
// Trial-only timing. No pixel data, surface titles, or user content.
#include <GLES3/gl32.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <ctime>
namespace WebtopSceneProfile {
inline int mode() {
    static const int value = [] {
        const char* s = std::getenv("WEBTOP_SCENE_TIMING");
        if (!s) return 0;
        if (!std::strcmp(s, "stage")) return 1;
        if (!std::strcmp(s, "element")) return 2;
        if (!std::strcmp(s, "state")) return 3;
        return 0;
    }();
    return value;
}
inline FILE* logFile() {
    static FILE* f = [] {
        if (auto* file = std::fopen("/tmp/webtop-scene-profile.csv", "w")) {
            std::setvbuf(file, nullptr, _IOLBF, 0);
            std::fputs("start_ns,event,wall_us,process_cpu_us,pixels,rects,live_blur,pre_blur\n", file);
            return file;
        }
        return static_cast<FILE*>(nullptr);
    }();
    return f;
}
inline uint64_t ns(clockid_t clock) {
    timespec t{};
    clock_gettime(clock, &t);
    return uint64_t(t.tv_sec) * 1000000000ULL + uint64_t(t.tv_nsec);
}
inline thread_local bool normalScene = false;
struct Scope {
    const char* label;
    bool enabled;
    uint64_t wall = 0, cpu = 0;
    int64_t pixels = 0;
    int rects = 0;
    bool liveBlur = false, preBlur = false;
    Scope(const char* name, bool on) : label(name), enabled(on) {
        if (!enabled) return;
        // Drain earlier queued work outside this measurement, then measure
        // submission plus completion, including Mesa worker CPU.
        glFinish();
        wall = ns(CLOCK_MONOTONIC);
        cpu = ns(CLOCK_PROCESS_CPUTIME_ID);
    }
    ~Scope() {
        if (!enabled) return;
        glFinish();
        const auto end = ns(CLOCK_MONOTONIC), cend = ns(CLOCK_PROCESS_CPUTIME_ID);
        if (auto* f = logFile())
            std::fprintf(f, "%llu,%s,%.3f,%.3f,%lld,%d,%d,%d\n",
                (unsigned long long)wall, label, (end-wall)/1000.0, (cend-cpu)/1000.0,
                (long long)pixels, rects, int(liveBlur), int(preBlur));
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
}
