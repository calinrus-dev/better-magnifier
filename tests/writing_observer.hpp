// Opt-in local diagnostic. Retain counts only. No keyboard hook, window titles,
// document text, screenshots, focus changes or magnification writes.
#pragma once
namespace writing_observer {
struct Excursion {
    POINT anchor{};
    ULONGLONG started = 0;
    bool away = false;
    static long distance(POINT a, POINT b) {
        return std::max(std::abs(a.x-b.x), std::abs(a.y-b.y));
    }
    bool returned(POINT previous, POINT current, ULONGLONG now) {
        if (started && now-started > 1500) started = 0;
        if (!started) {
            if (!distance(previous, current)) return false;
            anchor = previous; started = now; away = false;
        }
        const auto displacement = distance(current, anchor);
        if (displacement >= 16) away = true;
        if (away && displacement <= 4) { started = 0; return true; }
        return false;
    }
};

inline bool selfTest() {
    Excursion excursion;
    return !excursion.returned({0,0},{6,0},10) && !excursion.returned({6,0},{14,0},20) &&
           !excursion.returned({14,0},{20,0},30) && excursion.returned({20,0},{2,0},1000) &&
           !excursion.returned({2,0},{2,30},1100) && !excursion.returned({2,30},{2,0},3100);
}

int run() {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    runtime::Zoom inspector;
    if (!inspector.initialize(false, false)) return 3;
    using ClassicReader = BOOL (WINAPI*)(float*,int*,int*);
    const auto classic = reinterpret_cast<ClassicReader>(GetProcAddress(GetModuleHandleW(L"Magnification.dll"), "MagGetFullscreenTransform"));
    const auto perMonitor = runtime::ZoomBorder::resolveMonitorTransform();
    unsigned samples = 0, magnified = 0, withCaret = 0, caretChanges = 0, focusChanges = 0, returns = 0;
    HWND lastForeground = nullptr, lastFocus = nullptr;
    POINT lastCaret{}, lastPointer{}, lastView{};
    HMONITOR lastMonitor = nullptr;
    bool hadCaret = false;
    double lastScale = 0;
    Excursion excursion;
    const ULONGLONG start = GetTickCount64();
    while (GetTickCount64() - start < 20000) {
        Sleep(8);
        ++samples;
        const HWND foreground = GetForegroundWindow();
        GUITHREADINFO info{};
        info.cbSize = sizeof(info);
        const bool hasInfo = foreground && GetGUIThreadInfo(GetWindowThreadProcessId(foreground, nullptr), &info);
        POINT caret{info.rcCaret.left, info.rcCaret.top}, pointer{};
        const bool hasCaret = hasInfo && info.hwndCaret && ClientToScreen(info.hwndCaret, &caret);
        const bool hasPointer = GetCursorPos(&pointer);
        HMONITOR monitor = MonitorFromPoint(hasCaret ? caret : pointer, MONITOR_DEFAULTTONEAREST);
        float global = 1;
        int x = 0, y = 0;
        const bool globalActive = classic && classic(&global, &x, &y) && std::isfinite(global) && global > 1 && global <= 16;
        double scale = global;
        const bool active = globalActive || (perMonitor && perMonitor(monitor, &scale, &x, &y) &&
                                              std::isfinite(scale) && scale > 1 && scale <= 16);
        if (!active || !foreground || !hasPointer) {
            hadCaret = false; lastForeground = nullptr; lastScale = 0; excursion.started = 0;
            continue;
        }
        ++magnified;
        if (hasCaret) ++withCaret;
        const bool sameWindow = foreground == lastForeground;
        if (sameWindow && hasInfo && lastFocus && lastFocus != info.hwndFocus) ++focusChanges;
        if (sameWindow && hasCaret && hadCaret && Excursion::distance(caret, lastCaret)) ++caretChanges;
        const POINT view{x,y};
        if (sameWindow && monitor == lastMonitor && std::abs(scale-lastScale) < .001 &&
            pointer.x == lastPointer.x && pointer.y == lastPointer.y) {
            if (excursion.returned(lastView, view, GetTickCount64())) ++returns;
        } else excursion.started = 0;
        lastForeground = foreground; lastFocus = info.hwndFocus; lastMonitor = monitor;
        lastPointer = pointer; lastView = view; lastScale = scale; hadCaret = hasCaret; lastCaret = caret;
    }
    std::cout << "{\"schemaVersion\":1,\"mode\":\"observe-writing\",\"samples\":" << samples
              << ",\"magnifiedSamples\":" << magnified << ",\"win32CaretSamples\":" << withCaret
              << ",\"caretPositionChanges\":" << caretChanges << ",\"focusChangesWithinWindow\":" << focusChanges
              << ",\"stationaryPointerViewportReturns\":" << returns << "}\n";
    return magnified ? 0 : 3;
}
}
