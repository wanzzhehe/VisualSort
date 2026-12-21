// VisualSort - Win32 + GDI+ front end.
// Entry point, DPI handling, double-buffered painting and message routing.
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <memory>
#include <string>
#include <vector>

#include <windows.h>
#include <objidl.h>
#include <shellapi.h>

namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>

#include "app/app.h"
#include "app/frame_trace.h"

namespace {

constexpr int kMinClientWidth = 1160;
constexpr int kMinClientHeight = 672;
// Frameless custom frame: keep the standard captioned overlapped window style
// (WS_OVERLAPPEDWINDOW includes WS_CAPTION / WS_SYSMENU / WS_THICKFRAME and the
// min/max boxes) because DWM and the shell key smooth minimize / maximize /
// restore animations, snap and taskbar transitions on those style bits. The
// visual frame is hidden by returning 0 from WM_NCCALCSIZE and drawing the
// title bar ourselves.
constexpr DWORD kWindowStyle = WS_OVERLAPPEDWINDOW;

struct BackBuffer {
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ oldBitmap = nullptr;
    int width = 0;
    int height = 0;
};

vs::App* gApp = nullptr;
BackBuffer gBackBuffer;
bool gTrackingMouse = false;

using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using GetDpiForSystemFn = UINT(WINAPI*)();
using GetSystemMetricsForDpiFn = int(WINAPI*)(int, UINT);
using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(HANDLE);
using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);

UINT GetDpiForWindowSafe(HWND hwnd) {
    static auto fn = reinterpret_cast<GetDpiForWindowFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    if (fn) {
        const UINT dpi = fn(hwnd);
        if (dpi != 0) return dpi;
    }
    HDC dc = GetDC(hwnd);
    const UINT dpi = dc ? static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSX)) : 96U;
    if (dc) ReleaseDC(hwnd, dc);
    return dpi == 0 ? 96U : dpi;
}

UINT GetDpiForSystemSafe() {
    static auto fn = reinterpret_cast<GetDpiForSystemFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem")));
    if (fn) {
        const UINT dpi = fn();
        if (dpi != 0) return dpi;
    }
    HDC dc = GetDC(nullptr);
    const UINT dpi = dc ? static_cast<UINT>(GetDeviceCaps(dc, LOGPIXELSX)) : 96U;
    if (dc) ReleaseDC(nullptr, dc);
    return dpi == 0 ? 96U : dpi;
}

int SystemMetricForDpiSafe(int index, UINT dpi) {
    static auto fn = reinterpret_cast<GetSystemMetricsForDpiFn>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi")));
    if (fn) return fn(index, dpi);
    return MulDiv(GetSystemMetrics(index), static_cast<int>(dpi), 96);
}

bool gUseRoundedRegionFallback = false;

void EnableDpiAwareness() {
    static auto fn = reinterpret_cast<SetProcessDpiAwarenessContextFn>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")));
    if (fn) {
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        if (fn(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4)))) return;
    }
    SetProcessDPIAware();
}

float LogicalMouseX(LPARAM lParam) {
    const float scale = gApp ? std::max(0.5f, gApp->DpiScale()) : 1.0f;
    return static_cast<float>(static_cast<short>(LOWORD(lParam))) / scale;
}

float LogicalMouseY(LPARAM lParam) {
    const float scale = gApp ? std::max(0.5f, gApp->DpiScale()) : 1.0f;
    return static_cast<float>(static_cast<short>(HIWORD(lParam))) / scale;
}

void ReleaseBackBuffer() {
    if (gBackBuffer.dc) {
        if (gBackBuffer.oldBitmap) SelectObject(gBackBuffer.dc, gBackBuffer.oldBitmap);
        if (gBackBuffer.bitmap) DeleteObject(gBackBuffer.bitmap);
        DeleteDC(gBackBuffer.dc);
    }
    gBackBuffer = BackBuffer{};
}

void EnsureBackBuffer(HWND hwnd, int width, int height) {
    if (gBackBuffer.dc && gBackBuffer.width == width && gBackBuffer.height == height) return;
    ReleaseBackBuffer();
    HDC screen = GetDC(hwnd);
    gBackBuffer.dc = CreateCompatibleDC(screen);
    gBackBuffer.bitmap = CreateCompatibleBitmap(screen, width, height);
    gBackBuffer.oldBitmap = SelectObject(gBackBuffer.dc, gBackBuffer.bitmap);
    gBackBuffer.width = width;
    gBackBuffer.height = height;
    ReleaseDC(hwnd, screen);
}

int ScaleForDpi(int logical, UINT dpi) {
    return MulDiv(logical, static_cast<int>(dpi), 96);
}

// Applies rounded window corners (and a dark DWM border) so the borderless
// custom frame gets smooth anti-aliased corners with a shadow on Windows 11;
// older systems fall back to a rounded window region kept in sync on WM_SIZE.
void ApplyRoundedWindowCorners(HWND hwnd) {
    static auto dwmSetWindowAttribute = []() -> DwmSetWindowAttributeFn {
        HMODULE dwmapi = LoadLibraryW(L"dwmapi.dll");
        return dwmapi ? reinterpret_cast<DwmSetWindowAttributeFn>(
                            reinterpret_cast<void*>(GetProcAddress(dwmapi, "DwmSetWindowAttribute")))
                      : nullptr;
    }();
    if (dwmSetWindowAttribute) {
        const DWORD cornerPreference = 2;  // DWMWCP_ROUND
        const BOOL darkMode = TRUE;
        const COLORREF borderColor = 0x0042291C;  // matches pal::HeaderLine (0x1C2942)
        const HRESULT cornerResult =
            dwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &cornerPreference,
                                  sizeof(cornerPreference));
        dwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkMode, sizeof(darkMode));
        if (SUCCEEDED(cornerResult)) {
            // DWM draws its own border around the rounded frame; tint it dark.
            dwmSetWindowAttribute(hwnd, 34 /* DWMWA_BORDER_COLOR */, &borderColor, sizeof(borderColor));
            gUseRoundedRegionFallback = false;
            return;
        }
    }
    gUseRoundedRegionFallback = true;
}

void UpdateRoundedRegion(HWND hwnd) {
    if (!gUseRoundedRegionFallback) return;
    if (IsZoomed(hwnd) || IsIconic(hwnd)) {
        SetWindowRgn(hwnd, nullptr, TRUE);
        return;
    }
    RECT wr{};
    GetWindowRect(hwnd, &wr);
    const int width = std::max(1, static_cast<int>(wr.right - wr.left));
    const int height = std::max(1, static_cast<int>(wr.bottom - wr.top));
    const UINT dpi = GetDpiForWindowSafe(hwnd);
    const int diameter = std::max(4, ScaleForDpi(16, dpi));
    HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, diameter, diameter);
    if (region) SetWindowRgn(hwnd, region, TRUE);  // system owns the region on success
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            const UINT dpi = GetDpiForWindowSafe(hwnd);
            // The window is fully client-drawn (WM_NCCALCSIZE), so the window
            // rect equals the client rect: no frame border to add. Let Windows
            // compute the standard maximized rect (keeps DWM shell animations);
            // WM_NCCALCSIZE clamps the maximized client area to the work area.
            info->ptMinTrackSize.x = ScaleForDpi(kMinClientWidth, dpi);
            info->ptMinTrackSize.y = ScaleForDpi(kMinClientHeight, dpi);
            return 0;
        }

        case WM_NCCALCSIZE:
            if (wParam == TRUE) {
                auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
                if (IsZoomed(hwnd)) {
                    // A standard maximized overlapped window extends slightly
                    // beyond the work area (invisible resize borders); keep the
                    // client area exactly on the work area so nothing is clipped.
                    MONITORINFO monitor{};
                    monitor.cbSize = sizeof(monitor);
                    if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)) {
                        params->rgrc[0] = monitor.rcWork;
                    }
                }
                // Return 0: the remaining non-client frame is removed so the
                // dark UI reaches every window edge (resize borders and caption
                // dragging are handled in WM_NCHITTEST).
                return 0;
            }
            return DefWindowProcW(hwnd, message, wParam, lParam);

        case WM_NCHITTEST: {
            // Resize edges, custom title bar drag area (HTCAPTION) and client
            // controls (caption buttons / sound toggle -> HTCLIENT).
            if (!gApp) return HTCLIENT;
            POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            const UINT dpi = GetDpiForWindowSafe(hwnd);
            const int frameX = SystemMetricForDpiSafe(SM_CXSIZEFRAME, dpi) +
                               SystemMetricForDpiSafe(SM_CXPADDEDBORDER, dpi);
            const int frameY = SystemMetricForDpiSafe(SM_CYSIZEFRAME, dpi) +
                               SystemMetricForDpiSafe(SM_CXPADDEDBORDER, dpi);
            if (!IsZoomed(hwnd)) {
                const bool left = pt.x >= wr.left && pt.x < wr.left + frameX;
                const bool right = pt.x <= wr.right && pt.x > wr.right - frameX;
                const bool top = pt.y >= wr.top && pt.y < wr.top + frameY;
                const bool bottom = pt.y <= wr.bottom && pt.y > wr.bottom - frameY;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }
            ScreenToClient(hwnd, &pt);
            const float scale = std::max(0.5f, gApp->DpiScale());
            const float lx = static_cast<float>(pt.x) / scale;
            const float ly = static_cast<float>(pt.y) / scale;
            if (ly >= 0.0f && ly < vs::ui::kTitleBarHeight) {
                return gApp->IsTitleBarClientArea(lx, ly) ? HTCLIENT : HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_SIZE: {
            UpdateRoundedRegion(hwnd);
            if (gApp) {
                const int w = LOWORD(lParam);
                const int h = HIWORD(lParam);
                const float scale = static_cast<float>(GetDpiForWindowSafe(hwnd)) / 96.0f;
                gApp->OnResize(w, h, scale);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_DPICHANGED: {
            const UINT newDpi = HIWORD(wParam);
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                         suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            if (gApp) {
                RECT client{};
                GetClientRect(hwnd, &client);
                gApp->OnResize(client.right - client.left, client.bottom - client.top,
                               static_cast<float>(newDpi) / 96.0f);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            const int width = rc.right - rc.left;
            const int height = rc.bottom - rc.top;
            if (gApp && width > 0 && height > 0) {
                EnsureBackBuffer(hwnd, width, height);
                if (gBackBuffer.dc) {
                    VS_TRACE_PAINT_BEGIN();
                    {
                        Gdiplus::Graphics g(gBackBuffer.dc);
                        g.SetPageUnit(Gdiplus::UnitPixel);
                        const float scale = std::max(0.5f, gApp->DpiScale());
                        g.ScaleTransform(scale, scale);
                        gApp->Render(g);
                        g.Flush(Gdiplus::FlushIntentionSync);
                    }
                    VS_TRACE_PAINT_RENDERED();
                    BitBlt(hdc, 0, 0, width, height, gBackBuffer.dc, 0, 0, SRCCOPY);
                    VS_TRACE_PAINT_END();
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (gApp) {
                if (!gTrackingMouse) {
                    TRACKMOUSEEVENT tme{};
                    tme.cbSize = sizeof(tme);
                    tme.dwFlags = TME_LEAVE;
                    tme.hwndTrack = hwnd;
                    TrackMouseEvent(&tme);
                    gTrackingMouse = true;
                }
                const float x = LogicalMouseX(lParam);
                const float y = LogicalMouseY(lParam);
                gApp->OnMouseMove(x, y);
                SetCursor(gApp->CursorAt(x, y));
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            gTrackingMouse = false;
            if (gApp) gApp->OnMouseLeave();
            return 0;

        case WM_LBUTTONDOWN:
            SetFocus(hwnd);
            if (gApp) gApp->OnLButtonDown(LogicalMouseX(lParam), LogicalMouseY(lParam));
            return 0;

        case WM_LBUTTONDBLCLK:
            if (gApp) gApp->OnLButtonDoubleClick(LogicalMouseX(lParam), LogicalMouseY(lParam));
            return 0;

        case WM_LBUTTONUP:
            if (gApp) gApp->OnLButtonUp(LogicalMouseX(lParam), LogicalMouseY(lParam));
            return 0;

        case WM_MOUSEWHEEL: {
            if (gApp) {
                POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
                ScreenToClient(hwnd, &pt);
                const float scale = std::max(0.5f, gApp->DpiScale());
                const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                gApp->OnMouseWheel(static_cast<float>(pt.x) / scale, static_cast<float>(pt.y) / scale, delta, shift);
            }
            return 0;
        }

        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT && gApp) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                const float scale = std::max(0.5f, gApp->DpiScale());
                SetCursor(gApp->CursorAt(static_cast<float>(pt.x) / scale, static_cast<float>(pt.y) / scale));
                return TRUE;
            }
            break;

        case WM_KEYDOWN:
            if (gApp) gApp->OnKeyDown(wParam);
            return 0;

        case WM_CHAR:
            if (gApp) gApp->OnChar(static_cast<wchar_t>(wParam));
            return 0;

        case WM_TIMER:
            if (gApp) gApp->OnTimer(static_cast<int>(wParam));
            return 0;

        case WM_KILLFOCUS:
            if (gApp) gApp->OnKillFocus();
            return 0;

        case WM_SETFOCUS:
            if (gApp) gApp->OnSetFocus();
            return 0;

        case WM_ENTERSIZEMOVE:
            if (gApp) gApp->OnEnterSizeMove();
            return 0;

        case WM_EXITSIZEMOVE:
            if (gApp) gApp->OnExitSizeMove();
            return 0;

        case WM_DROPFILES: {
            HDROP drop = reinterpret_cast<HDROP>(wParam);
            const UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
            std::vector<std::wstring> paths;
            paths.reserve(count);
            for (UINT i = 0; i < count; ++i) {
                const UINT length = DragQueryFileW(drop, i, nullptr, 0);
                if (length == 0) continue;
                std::wstring path(static_cast<std::size_t>(length) + 1, L'\0');
                const UINT copied = DragQueryFileW(drop, i, path.data(), length + 1);
                path.resize(copied);
                paths.push_back(std::move(path));
            }
            DragFinish(drop);
            if (gApp) gApp->OnFilesDropped(paths);
            return 0;
        }

        case WM_DESTROY:
            if (gApp) {
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                delete gApp;
                gApp = nullptr;
            }
            ReleaseBackBuffer();
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE /*previousInstance*/, LPSTR /*commandLine*/, int /*showCommand*/) {
    EnableDpiAwareness();

    Gdiplus::GdiplusStartupInput gdiplusInput;
    ULONG_PTR gdiplusToken = 0;
    if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusInput, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"无法初始化 GDI+。", L"VisualSort", MB_ICONERROR | MB_OK);
        return 1;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"VisualSortMainWindow";
    HICON icon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
    HICON smallIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                                    GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    if (!icon) icon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!smallIcon) smallIcon = icon;
    wc.hIcon = icon;
    wc.hIconSm = smallIcon;
    if (!RegisterClassExW(&wc)) {
        Gdiplus::GdiplusShutdown(gdiplusToken);
        return 1;
    }

    const UINT systemDpi = GetDpiForSystemSafe();
    const float scale = static_cast<float>(systemDpi) / 96.0f;
    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const float workWidth = static_cast<float>(workArea.right - workArea.left) / scale;
    const float workHeight = static_cast<float>(workArea.bottom - workArea.top) / scale;

    float clientLogicalW = std::clamp(workWidth - 32.0f, 900.0f, 1440.0f);
    float clientLogicalH = std::clamp(workHeight - 16.0f, 600.0f, 900.0f);

    auto computeWindowRect = [&](float logicalW, float logicalH) {
        // Client rect == window rect (borderless custom frame).
        return RECT{0, 0, static_cast<LONG>(std::lround(logicalW * scale)),
                    static_cast<LONG>(std::lround(logicalH * scale))};
    };
    RECT windowRect = computeWindowRect(clientLogicalW, clientLogicalH);
    // If the outer frame is taller/wider than the work area, trim the client size (never below the usable minimum).
    for (int attempt = 0; attempt < 3; ++attempt) {
        const int ww = windowRect.right - windowRect.left;
        const int wh = windowRect.bottom - windowRect.top;
        bool adjusted = false;
        if (ww > workArea.right - workArea.left) {
            clientLogicalW = std::max(1160.0f, clientLogicalW - static_cast<float>(ww - (workArea.right - workArea.left)) / scale);
            adjusted = true;
        }
        if (wh > workArea.bottom - workArea.top) {
            clientLogicalH = std::max(672.0f,
                                      clientLogicalH - static_cast<float>(wh - (workArea.bottom - workArea.top)) / scale);
            adjusted = true;
        }
        if (!adjusted) break;
        windowRect = computeWindowRect(clientLogicalW, clientLogicalH);
    }
    const int windowW = windowRect.right - windowRect.left;
    const int windowH = windowRect.bottom - windowRect.top;
    const int windowX = workArea.left + std::max(0L, (workArea.right - workArea.left - windowW) / 2);
    const int windowY = workArea.top + std::max(0L, (workArea.bottom - workArea.top - windowH) / 2);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"VisualSort — 排序算法可视化", kWindowStyle,
                                windowX, windowY, windowW, windowH, nullptr, nullptr, instance, nullptr);
    if (!hwnd) {
        Gdiplus::GdiplusShutdown(gdiplusToken);
        return 1;
    }

    // Force WM_NCCALCSIZE so the client area immediately covers the whole
    // window (without this the initial overlapped caption frame is shown).
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    ApplyRoundedWindowCorners(hwnd);

    gApp = new vs::App(hwnd);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(gApp));
    DragAcceptFiles(hwnd, TRUE);
    RECT client{};
    GetClientRect(hwnd, &client);
    gApp->OnResize(client.right - client.left, client.bottom - client.top,
                   static_cast<float>(GetDpiForWindowSafe(hwnd)) / 96.0f);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    // Frame-driven message loop. Animation is pumped from the loop instead of
    // WM_TIMER: SetTimer quantises short intervals to the ~15.6 ms system tick
    // and occasionally drops a slot, which showed up as periodic 31 ms frames.
    // PumpAnimation() decides when a new frame is due; UpdateWindow() then
    // renders it synchronously so painting never waits behind timer messages.
    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        VS_TRACE_FRAME_BEGIN();
        vs::App::AnimPumpResult pump = vs::App::AnimPumpResult::Idle;
        if (gApp) pump = gApp->PumpAnimation();
        VS_TRACE_FRAME_PUMPED();
        if (pump == vs::App::AnimPumpResult::Paint) {
            UpdateWindow(hwnd);  // paint the invalidated client area right now
        }
        VS_TRACE_FRAME_END(pump == vs::App::AnimPumpResult::Paint);
        if (pump == vs::App::AnimPumpResult::Idle) {
            VS_TRACE_IDLE();
            WaitMessage();
        } else {
            // High-resolution (1 ms) sleep keeps the pump light while still
            // waking often enough to hit a steady ~60 fps cadence.
            VS_TRACE_WAIT_BEGIN();
            MsgWaitForMultipleObjectsEx(0, nullptr, 1, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            VS_TRACE_WAIT_END();
        }
    }

    VS_TRACE_FLUSH();

    Gdiplus::GdiplusShutdown(gdiplusToken);
    return static_cast<int>(msg.wParam);
}
