#include "app/frame_trace.h"

#if defined(VISUALSORT_ENABLE_TRACE)

#include <cstdint>
#include <cstdio>
#include <vector>

#include <windows.h>

namespace vs::trace {

namespace {

double NowMs() {
    static LARGE_INTEGER freq{};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    return 1000.0 * static_cast<double>(counter.QuadPart) / static_cast<double>(freq.QuadPart);
}

std::uint64_t ThreadCycles() {
    std::uint64_t cycles = 0;
    QueryThreadCycleTime(GetCurrentThread(), &cycles);
    return cycles;
}

struct FrameRec {
    double t;
    double gap;
    double paint;
    double render;
    double blt;
    double wait;
    double pump;
    std::uint64_t renderCycles;
    std::uint64_t paintCycles;
    unsigned gdi;
};

struct State {
    State() { frames.reserve(16384); }
    std::vector<FrameRec> frames;
    double paintStart = 0.0;
    double renderEnd = 0.0;
    double paintEnd = 0.0;
    double lastPaintEnd = 0.0;
    double frameStart = 0.0;
    double pumpEnd = 0.0;
    double waitStart = 0.0;
    double lastWait = 0.0;
    std::uint64_t paintStartCycles = 0;
    std::uint64_t renderEndCycles = 0;
    std::uint64_t paintEndCycles = 0;
    unsigned paintGdi = 0;
};

State& TraceState() {
    static State state;
    return state;
}

}  // namespace

void PaintBegin() {
    State& s = TraceState();
    s.paintStart = NowMs();
    s.paintStartCycles = ThreadCycles();
}

void PaintRendered() {
    State& s = TraceState();
    s.renderEnd = NowMs();
    s.renderEndCycles = ThreadCycles();
}

void PaintEnd() {
    State& s = TraceState();
    s.paintEnd = NowMs();
    s.paintEndCycles = ThreadCycles();
    s.paintGdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
}

void FrameBegin() {
    TraceState().frameStart = NowMs();
}

void FramePumped() {
    TraceState().pumpEnd = NowMs();
}

void FrameEnd(bool painted) {
    if (!painted) return;
    State& s = TraceState();
    if (s.paintEnd <= 0.0 || s.paintEnd == s.lastPaintEnd) return;
    FrameRec rec{s.paintEnd,
                 s.lastPaintEnd > 0.0 ? s.paintEnd - s.lastPaintEnd : 0.0,
                 s.paintEnd - s.paintStart,
                 s.renderEnd - s.paintStart,
                 s.paintEnd - s.renderEnd,
                 s.lastWait,
                 s.pumpEnd - s.frameStart,
                 s.renderEndCycles - s.paintStartCycles,
                 s.paintEndCycles - s.paintStartCycles,
                 s.paintGdi};
    s.frames.push_back(rec);
    s.lastPaintEnd = s.paintEnd;
}

void WaitBegin() {
    TraceState().waitStart = NowMs();
}

void WaitEnd() {
    State& s = TraceState();
    s.lastWait = NowMs() - s.waitStart;
}

void Idle() {
    TraceState().lastWait = 0.0;
}

void Flush() {
    State& s = TraceState();
    if (FILE* f = std::fopen("visualsort_trace.csv", "w")) {
        std::fprintf(f,
                     "time_ms,gap_ms,paint_ms,render_ms,blt_ms,wait_ms,pump_ms,render_cycles,paint_cycles,"
                     "gdi_objects\n");
        for (const FrameRec& r : s.frames) {
            std::fprintf(f, "%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%llu,%llu,%u\n", r.t, r.gap, r.paint, r.render,
                         r.blt, r.wait, r.pump, static_cast<unsigned long long>(r.renderCycles),
                         static_cast<unsigned long long>(r.paintCycles), r.gdi);
        }
        std::fclose(f);
    }
}

}  // namespace vs::trace

#endif
