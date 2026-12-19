#pragma once

// Lightweight, compile-time optional frame trace hooks.
//
// Enable with -DVISUALSORT_ENABLE_TRACE=ON. When disabled every macro expands
// to a no-op, keeping the normal build free of trace overhead and I/O. When
// enabled the app collects per-frame timings in memory and writes
// visualsort_trace.csv when the window closes normally.

#if defined(VISUALSORT_ENABLE_TRACE)

namespace vs::trace {

void PaintBegin();
void PaintRendered();
void PaintEnd();
void FrameBegin();
void FramePumped();
void FrameEnd(bool painted);
void WaitBegin();
void WaitEnd();
void Idle();
void Flush();

}  // namespace vs::trace

#define VS_TRACE_PAINT_BEGIN() ::vs::trace::PaintBegin()
#define VS_TRACE_PAINT_RENDERED() ::vs::trace::PaintRendered()
#define VS_TRACE_PAINT_END() ::vs::trace::PaintEnd()
#define VS_TRACE_FRAME_BEGIN() ::vs::trace::FrameBegin()
#define VS_TRACE_FRAME_PUMPED() ::vs::trace::FramePumped()
#define VS_TRACE_FRAME_END(painted) ::vs::trace::FrameEnd(painted)
#define VS_TRACE_WAIT_BEGIN() ::vs::trace::WaitBegin()
#define VS_TRACE_WAIT_END() ::vs::trace::WaitEnd()
#define VS_TRACE_IDLE() ::vs::trace::Idle()
#define VS_TRACE_FLUSH() ::vs::trace::Flush()

#else

#define VS_TRACE_PAINT_BEGIN() ((void)0)
#define VS_TRACE_PAINT_RENDERED() ((void)0)
#define VS_TRACE_PAINT_END() ((void)0)
#define VS_TRACE_FRAME_BEGIN() ((void)0)
#define VS_TRACE_FRAME_PUMPED() ((void)0)
#define VS_TRACE_FRAME_END(painted) ((void)0)
#define VS_TRACE_WAIT_BEGIN() ((void)0)
#define VS_TRACE_WAIT_END() ((void)0)
#define VS_TRACE_IDLE() ((void)0)
#define VS_TRACE_FLUSH() ((void)0)

#endif
