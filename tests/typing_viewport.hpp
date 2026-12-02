// Visible opt-in Win32 EDIT fixture. All character messages target a child
// created on this thread. The pointer is observed and never repositioned.
#pragma once
namespace typing_fixture {
struct Editor {
    HWND window = nullptr, edit = nullptr;
    Editor(const RECT& bounds, bool manual) {
        const int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
        window = CreateWindowExW(0, L"STATIC", L"Better Magnifier typing test", WS_OVERLAPPEDWINDOW,
                                 bounds.left + width / 30, bounds.top + height / 5,
                                 width * 14 / 15, height * 3 / 5, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!window) return;
        RECT client{};
        GetClientRect(window, &client);
        edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                               16, (client.bottom - client.top) / 2, client.right - 32, 34,
                               window, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!edit) return;
        SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(ANSI_FIXED_FONT)), TRUE);
        if (manual) {
            const bool spanish = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH;
            CreateWindowExW(0, L"STATIC", spanish ? L"Escribe en el campo durante 20 segundos." : L"Type in this field for 20 seconds.",
                            WS_CHILD | WS_VISIBLE, 16, client.bottom / 2 - 38, client.right - 32, 30,
                            window,nullptr,GetModuleHandleW(nullptr),nullptr);
        }
        ShowWindow(window, SW_SHOWNORMAL);
        SetForegroundWindow(window);
        SetFocus(edit);
        UpdateWindow(window);
    }
    ~Editor() { if (window && IsWindow(window)) DestroyWindow(window); }
    bool ownsFocus() const {
        return edit && IsWindow(edit) && GetForegroundWindow() == window && GetFocus() == edit;
    }
    bool typeKey(UINT vk) const {
        if (!ownsFocus()) return false;
        // Normal TranslateMessage processing generates WM_CHAR for this exact
        // child HWND. A foreground change cannot redirect messages to another app.
        const LPARAM scan = static_cast<LPARAM>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC)) << 16;
        return PostMessageW(edit, WM_KEYDOWN, vk, scan | 1) &&
               PostMessageW(edit, WM_KEYUP, vk, scan | (1u << 30) | (1u << 31) | 1);
    }
};
void pump() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}
struct Sample {
    double ms, scale, left, top;
    double classicScale = 0, monitorScale = 0;
    int classicX = 0, classicY = 0, monitorX = 0, monitorY = 0;
    int typed, caretX, caretY, pointerX, pointerY;
    bool writing = false;
};
struct Events {
    static inline unsigned focus = 0, caret = 0;
    static void CALLBACK observe(HWINEVENTHOOK, DWORD event, HWND, LONG object, LONG, DWORD, DWORD) {
        if (event == EVENT_OBJECT_FOCUS) ++focus;
        else if (object == OBJID_CARET) ++caret;
    }
    HWINEVENTHOOK focusHook, caretHook;
    Events() : focusHook(SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, nullptr, observe,
                                         GetCurrentProcessId(), GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT)),
               caretHook(SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, observe,
                                         GetCurrentProcessId(), GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT)) {}
    ~Events() {
        if (focusHook) UnhookWinEvent(focusHook);
        if (caretHook) UnhookWinEvent(caretHook);
    }
};
using ClassicReader = BOOL(WINAPI*)(float*, int*, int*);
bool sample(const Editor& editor, HMONITOR monitor, const RECT& rect, ClassicReader classic,
            runtime::ZoomBorder::ReadMonitorTransform perMonitor, Sample& result) {
    GUITHREADINFO info{};
    info.cbSize = sizeof(info);
    POINT cursor{};
    if (!GetGUIThreadInfo(GetCurrentThreadId(), &info) || info.hwndCaret != editor.edit || !GetCursorPos(&cursor)) return false;
    POINT caret{info.rcCaret.left, info.rcCaret.top};
    if (!ClientToScreen(info.hwndCaret, &caret)) return false;
    float legacy = 1;
    const bool readLegacy = classic && classic(&legacy, &result.classicX, &result.classicY) &&
                            std::isfinite(legacy) && legacy >= 1 && legacy <= 16;
    if (readLegacy) result.classicScale = legacy;
    double local = 1;
    const bool readMonitor = perMonitor && perMonitor(monitor,&local,&result.monitorX,&result.monitorY) &&
                             std::isfinite(local) && local >= 1 && local <= 16;
    if (readMonitor) result.monitorScale = local;
    if (readLegacy && (legacy > 1 || !readMonitor)) {
        result.scale = legacy; result.left = result.classicX + rect.left / legacy; result.top = result.classicY + rect.top / legacy;
    } else if (readMonitor) {
        result.scale = local; result.left = rect.left + result.monitorX; result.top = rect.top + result.monitorY;
    } else return false;
    result.caretX = caret.x; result.caretY = caret.y; result.pointerX = cursor.x; result.pointerY = cursor.y;
    return std::isfinite(result.scale) && result.scale >= 1 && result.scale <= 16;
}
int run(const wchar_t* tracePath, LONGLONG frequency, bool manual) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bridge::Mapping mapping;
    runtime::Zoom zoom;
    if (!mapping.open() || !mapping.hostAvailable() || !mapping.magnifierAvailable() || !zoom.initialize()) return 3;
    auto& r = *mapping.get();
    const double initial = mapping.nativeLevel();
    const double target = initial >= 1.5 ? initial : std::min(2.0, std::clamp(r.maxZoomPercent / 100.0, 1.0, 16.0));
    if (r.nativeViewMode != 2 || target < 1.5 || r.requestedSequence != r.appliedSequence) return 3;
    POINT pointer{};
    if (!GetCursorPos(&pointer)) return 3;
    const HMONITOR monitor = MonitorFromPoint(pointer, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(monitor, &mi)) return 3;
    const auto getClassic = reinterpret_cast<ClassicReader>(GetProcAddress(GetModuleHandleW(L"Magnification.dll"), "MagGetFullscreenTransform"));
    const auto getMonitor = runtime::ZoomBorder::resolveMonitorTransform();
    std::vector<Sample> samples;
    samples.reserve(manual ? 24576 : 8192);
    const int descriptor = tracePath ? _wopen(tracePath, _O_WRONLY | _O_CREAT | _O_EXCL | _O_TEXT, _S_IREAD | _S_IWRITE) : -1;
    FILE* trace = descriptor >= 0 ? _fdopen(descriptor, "w") : nullptr;
    if (descriptor >= 0 && !trace) _close(descriptor);
    if (tracePath && !trace) { std::cerr << "Provide a new writable trace path.\n"; return 2; }
    struct CloseFile { FILE* file; ~CloseFile() { if (file) std::fclose(file); } } closeTrace{trace};
    Editor editor(mi.rcWork, manual);
    Events events;
    if (!events.focusHook || !events.caretHook) return 3;
    for (unsigned i = 0; i < 50 && !editor.ownsFocus(); ++i) { pump(); Sleep(10); }
    if (!editor.ownsFocus()) { std::cerr << "Fixture did not receive focus. No zoom or typing.\n"; return 3; }
    RECT editBounds{};
    GetClientRect(editor.edit, &editBounds);
    HDC dc = GetDC(editor.edit);
    if (!dc) return 3;
    const auto oldFont = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
    SIZE cell{};
    const bool measured = GetTextExtentPoint32W(dc, L"m", 1, &cell) && cell.cx > 0;
    SelectObject(dc,oldFont); ReleaseDC(editor.edit, dc);
    if (!measured) return 3;
    const int columns = std::min(320L, (editBounds.right - 12) / cell.cx);
    const int initialColumns = manual ? 0 : columns / 10;
    std::wstring prefix(static_cast<std::size_t>(initialColumns), L' ');
    SetWindowTextW(editor.edit, prefix.c_str());
    SendMessageW(editor.edit, EM_SETSEL, prefix.size(), prefix.size());
    const int planned = columns * 3 / 4;
    LiveRun guard{mapping, LiveEpoch(r), r.requestedSequence, initial, initial};
    if (!guard.valid()) return 3;
    const bool changedZoom = std::abs(target - initial) > .005;
    const auto transfer = changedZoom ? guard.submit(target, 1500) : Transfer::Applied;
    const char* failure = transfer == Transfer::Applied ? nullptr : "zoomRequestFailed";
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    LARGE_INTEGER due{};
    due.QuadPart = -40000;
    if (!timer || !SetWaitableTimer(timer, &due, 4, nullptr, nullptr, FALSE)) failure = "samplingTimerUnavailable";
    int typed = 0;
    pump();
    unsigned focusBeforeTyping = events.focus, caretBeforeTyping = events.caret;
    unsigned lengthChanges = 0, markerChanges = 0, markerSamples = 0;
    LONG64 previousStamp = 0;
    LONG previousMoves = r.blockedCursorMoves, previousClips = r.blockedCursorClips;
    unsigned blockedMoves = 0, blockedClips = 0;
    const auto start = counter();
    double nextChar = 900;
    while (!failure) {
        pump();
        if (!editor.ownsFocus()) { failure = "focusLost"; break; }
        if (!guard.valid()) { failure = guard.interrupted; break; }
        const double ms = (counter() - start) * 1000.0 / frequency;
        if (ms > (manual ? 20000 : 6300)) break;
        if (manual) {
            const int length = GetWindowTextLengthW(editor.edit);
            if (length != typed) ++lengthChanges;
            typed = length;
        } else if (ms >= nextChar && typed < planned) {
            if (!typed) { focusBeforeTyping = events.focus; caretBeforeTyping = events.caret; }
            if (!editor.typeKey('M')) { failure = "focusOrMessageFailed"; break; }
            pump();
            ++typed;
            nextChar += 4500.0 / planned;
        }
        Sample s{};
        s.ms = ms; s.typed = typed; s.writing = manual ? lengthChanges != 0 : typed != 0;
        if (!sample(editor, monitor, mi.rcMonitor, getClassic, getMonitor, s)) { failure = "viewOrCaretUnavailable"; break; }
        samples.push_back(s);
        const LONG64 stamp = InterlockedCompareExchange64(&r.typingAt,0,0);
        const auto now = GetTickCount64();
        if (stamp > 0 && static_cast<ULONGLONG>(stamp) <= now && now - stamp <= 750 &&
            r.typingWindow == reinterpret_cast<LONG64>(editor.edit) && r.typingAt == stamp) {
            ++markerSamples;
            if (stamp != previousStamp) ++markerChanges;
            previousStamp = stamp;
        }
        const LONG moves = r.blockedCursorMoves, clips = r.blockedCursorClips;
        blockedMoves += static_cast<unsigned>(moves) - static_cast<unsigned>(previousMoves);
        blockedClips += static_cast<unsigned>(clips) - static_cast<unsigned>(previousClips);
        previousMoves = moves; previousClips = clips;
        if (MsgWaitForMultipleObjectsEx(1,&timer,100,QS_ALLINPUT,MWMO_INPUTAVAILABLE) == WAIT_FAILED) {
            failure = "sampleWaitFailed"; break;
        }
    }
    if (timer) { CancelWaitableTimer(timer); CloseHandle(timer); }
    const bool restored = guard.stimuli ? !guard.interrupted && guard.submit(initial, 1500, true) == Transfer::Applied
                                        : std::abs(mapping.nativeLevel() - initial) < .005;
    if (trace) {
        std::fputs("ms,typed,scale,left,top,caretX,caretY,pointerX,pointerY,classicScale,classicX,classicY,monitorScale,monitorX,monitorY\n",trace);
        for (const auto& s : samples) std::fprintf(trace,"%.3f,%d,%.5f,%.3f,%.3f,%d,%d,%d,%d,%.5f,%d,%d,%.5f,%d,%d\n",
            s.ms,s.typed,s.scale,s.left,s.top,s.caretX,s.caretY,s.pointerX,s.pointerY,
            s.classicScale,s.classicX,s.classicY,s.monitorScale,s.monitorX,s.monitorY);
    }
    const int inserted = IsWindow(editor.edit) ? GetWindowTextLengthW(editor.edit) - initialColumns : 0;
    long outside = 0, jumpsBack = 0, typingSamples = 0, classicZoomed = 0, monitorZoomed = 0;
    double maxBack = 0, high = 0, previous = 0, pointerRange = 0, minScale = 16, maxScale = 1;
    double leftMin = 0, leftMax = 0, topMin = 0, topMax = 0, outsideMs = 0, longestOutsideMs = 0, outsideRun = 0;
    bool previouslyOutside = false;
    std::vector<double> intervals;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto& s = samples[i];
        if (i) intervals.push_back(s.ms - samples[i-1].ms);
        if (!s.writing) continue;
        if (!typingSamples) {
            leftMin = leftMax = high = previous = s.left;
            topMin = topMax = s.top;
        }
        ++typingSamples;
        if (s.classicScale > 1) ++classicZoomed;
        if (s.monitorScale > 1) ++monitorZoomed;
        minScale = std::min(minScale,s.scale); maxScale = std::max(maxScale,s.scale);
        const double right = s.left + (mi.rcMonitor.right-mi.rcMonitor.left)/s.scale;
        const double bottom = s.top + (mi.rcMonitor.bottom-mi.rcMonitor.top)/s.scale;
        const bool nowOutside = s.caretX < s.left || s.caretX >= right || s.caretY < s.top || s.caretY >= bottom;
        if (previouslyOutside) {
            outsideMs += intervals.back();
            outsideRun += intervals.back();
            longestOutsideMs = std::max(longestOutsideMs, outsideRun);
        }
        if (!nowOutside) outsideRun = 0;
        previouslyOutside = nowOutside;
        outside += nowOutside;
        leftMin = std::min(leftMin,s.left); leftMax = std::max(leftMax,s.left);
        topMin = std::min(topMin,s.top); topMax = std::max(topMax,s.top);
        jumpsBack += previous - s.left >= 8;
        high = std::max(high, s.left); maxBack = std::max(maxBack, high - s.left); previous = s.left;
        pointerRange = std::max(pointerRange, std::hypot(double(s.pointerX-pointer.x),double(s.pointerY-pointer.y)));
    }
    std::sort(intervals.begin(),intervals.end());
    if (!failure && manual && !lengthChanges) failure = "noTypingObserved";
    if (!failure && ((!manual && inserted != planned) || !typingSamples || minScale < target - .02 || maxScale > target + .02))
        failure = "incompleteTypingOrUnsettledZoom";
    std::cout << "{\"schemaVersion\":1,\"mode\":\"" << (manual ? "manualTyping" : "typingFixture") << "\",\"samples\":" << samples.size()
              << ",\"medianIntervalMs\":" << (intervals.empty()?0:percentile(intervals,.5))
              << ",\"p95IntervalMs\":" << (intervals.empty()?0:percentile(intervals,.95))
              << ",\"typingSamples\":" << typingSamples;
    if (manual) std::cout << ",\"finalTextLength\":" << inserted << ",\"observedLengthChanges\":" << lengthChanges;
    else std::cout << ",\"plannedCharacters\":" << planned << ",\"typed\":" << inserted;
    std::cout << ",\"typingMarkerChanges\":" << markerChanges << ",\"typingMarkerSamples\":" << markerSamples
              << ",\"blockedCursorMoveDelta\":" << blockedMoves << ",\"blockedCursorClipDelta\":" << blockedClips
              << ",\"editFocusEventsWhileTyping\":" << events.focus - focusBeforeTyping
              << ",\"caretLocationEventsWhileTyping\":" << events.caret - caretBeforeTyping
              << ",\"outsideSamples\":" << outside << ",\"backwardJumps8px\":" << jumpsBack << ",\"maxBackwardPx\":" << maxBack
              << ",\"outsideMs\":" << outsideMs << ",\"longestOutsideMs\":" << longestOutsideMs
              << ",\"classicZoomedSamples\":" << classicZoomed << ",\"monitorZoomedSamples\":" << monitorZoomed
              << ",\"viewportSpanX\":" << leftMax-leftMin << ",\"viewportSpanY\":" << topMax-topMin
              << ",\"maxPointerDriftPx\":" << pointerRange << ",\"initialScale\":" << initial << ",\"testScale\":" << target
              << ",\"changedZoom\":" << (changedZoom?"true":"false") << ",\"restored\":" << (restored?"true":"false")
              << ",\"error\":\"" << (failure?failure:"") << "\"}\n";
    return failure || !restored ? 1 : 0;
}
} // namespace typing_fixture
