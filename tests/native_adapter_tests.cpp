// Exercise the production native WndProc with an in-memory protocol and fake
// Windows Magnifier callbacks. Never opens Magnifier or changes desktop zoom.
#define PINCH_ZOOM_STANDALONE
#define PINCH_ZOOM_NATIVE_TEST
#define wmain diagnostic_main
#include "../mods/kde-pinch-zoom.wh.cpp"
#undef wmain
#include <iostream>
#include <cstring>

namespace {
bridge::Record state{};
long percent = 100;
long currentMode = 2;
bool captureRendererFromUi = false;
int nullRendererWrites = 0;
int nativeReadPointCalls = 0, nativeReadRegistryCalls = 0, nativeReadDefaultCalls = 0;
const void* readingObject = nullptr;
void nativeReadPoint(void* self) { ++nativeReadPointCalls; readingObject = self; }
bool nativeReadRegistry(const void* self) { ++nativeReadRegistryCalls; readingObject = self; return false; }
bool nativeReadDefault(const void* self) { ++nativeReadDefaultCalls; readingObject = self; return true; }
int uiCalls = 0, directWrites = 0, persistedWrites = 0, cursorWarps = 0;
bool simulateReentrantClose = false;
bool deferUiRenderer = false;
bool rejectUiLevel = false;
long previousUiPercent = 0;
unsigned primeResumes = 0;
BOOL WINAPI recordPrimeResume(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (window == magnifier::messageWindow.load() && message == magnifier::updateMessage && !w && !l) ++primeResumes;
    return TRUE;
}
unsigned workerUpdates = 0;
BOOL WINAPI dispatchWorkerUpdate(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (window != magnifier::messageWindow.load() || message != magnifier::updateMessage || w || l) return FALSE;
    ++workerUpdates;
    magnifier::messages(window, message, w, l);
    return TRUE;
}
LRESULT closeResult = 0;
double lastFloat = 1;
pinch::View visibleView{};
int cameraMoves = 0;
bool restoredTarget = false;
int clipLimits = 0, clipReleases = 0;
BOOL WINAPI clipBackend(const RECT* rectangle) { if (rectangle) ++clipLimits; else ++clipReleases; return TRUE; }
BOOL WINAPI readView(float* level, int* x, int* y) { *level = static_cast<float>(visibleView.zoom); *x = visibleView.x; *y = visibleView.y; return TRUE; }
void moveView(void*, const RECT* rectangle, bool animated) { restoredTarget = animated; ++cameraMoves; visibleView.x = rectangle->left; visibleView.y = rectangle->top; }
void rendererCommand(void* self, int) { magnifier::change(self, 3.7f, nullptr); magnifier::option(self, 14, 100, false); }
void targetCommand(void*, int command) {
    percent = std::clamp<long>(percent + (command == 0x800a ? 100 : -100), 100, 1600);
    magnifier::change(reinterpret_cast<void*>(0x2000), percent / 100.0f, nullptr);
}
int originalWheelCalls = 0;
void nativeWheel(void*, int) { ++originalWheelCalls; }
LRESULT CALLBACK windowBackend(HWND, UINT, WPARAM, LPARAM) { return 321; }
LONG_PTR WINAPI existingObject(HWND, int index) { return index == GWLP_USERDATA ? 0x6789 : 0; }
HRESULT keeper(void** result) { *result = reinterpret_cast<void*>(0x1000); return S_OK; }
void (*modeReadProbe)() = nullptr;
long optionValue(void*, int name) {
    if (name == 4 && modeReadProbe) std::exchange(modeReadProbe, nullptr)();
    return name == 14 ? percent : name == 20 ? 100 : name == 4 ? currentMode : 2;
}
void cache(void*, int name, long value, bool save) {
    if (name == 14) percent = value;
    if (name == 4) currentMode = value;
    if (save) ++persistedWrites;
}
void apply(void* self, long value) {
    ++uiCalls;
    previousUiPercent = percent;
    if (rejectUiLevel) return;
    if (!deferUiRenderer) {
        visibleView.zoom = value / 100.0;
        if (!captureRendererFromUi) magnifier::rendererGeneration.fetch_add(1);
    }
    if (simulateReentrantClose) closeResult = magnifier::messages(nullptr, WM_CLOSE, 0, 0);
    // Native UI requests persistence; the mod must suppress that for a pinch.
    magnifier::option(self, 14, value, true);
    if (captureRendererFromUi && !deferUiRenderer) magnifier::change(reinterpret_cast<void*>(0x2000), value / 100.0f, nullptr);
}
void direct(void* self, float value, POINT*) { ++directWrites; if (!self) ++nullRendererWrites; lastFloat = value; visibleView.zoom = value; if (value <= 1) { visibleView.x = 0; visibleView.y = 0; } }
void command(void* self, int) { magnifier::moveMouse(self, POINT{10, 20}); magnifier::option(self, 14, percent + 100, true); }
void applyWithCursorRestore(void* self, long value) {
    magnifier::moveMouse(self, POINT{10, 20});
    const RECT shrinkingBounds{1, 2, 3, 4};
    magnifier::clipCursor(&shrinkingBounds);
    apply(self, value);
}
void cursorWarp(void*, POINT) { ++cursorWarps; }
void deliver(LONG target, LONG sequence, bridge::InputSource source = bridge::InputSource::Pinch) {
    state.requestRevision = state.zoomRevision;
    state.requestInputRevision = state.inputRevision;
    state.requestSource = static_cast<LONG>(source);
    state.requestedLevel = target;
    state.requestedSequence = sequence;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
}
}

int wmain() {
    int checks = 0;
    const auto require = [&](bool valid, const char* name) {
        if (!valid) { std::cerr << "FAIL " << name << '\n'; std::exit(1); }
        ++checks;
    };
    {
        using namespace magnifier;
        const bool previous = hiding.load();
        setHiding(!previous);
        require(visibilityPending.load(), "visibility work waits for the UI helper");
        const HWND target = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0,
            HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
        require(target != nullptr, "visibility test created a message-only window");
        messageWindow.store(target);
        queueVisibility();
        MSG queued{};
        require(!visibilityPending.load() &&
            PeekMessageW(&queued, target, kRefreshNativeVisibility, kRefreshNativeVisibility, PM_REMOVE),
            "new UI helper receives the pending visibility change");
        setHiding(!previous);
        require(!PeekMessageW(&queued, target, kRefreshNativeVisibility, kRefreshNativeVisibility, PM_REMOVE),
            "unchanged visibility does not enqueue another UI message");

        bridge::Record state{};
        NativeMapping owner;
        const auto pid = static_cast<LONG>(GetCurrentProcessId());
        state.hideUi = 1;
        state.controlEnabled = 1;
        state.magnifierReady = 1;
        state.nativeLevel = 10000;
        state.nativeCaps = compatibility::NativeBootstrapWindows;
        state.shellPid = pid;
        state.magnifierPid = pid;
        state.hostWindow = reinterpret_cast<LONG64>(target);
        state.heartbeat = static_cast<LONG64>(GetTickCount64());
        owner.useStagedTestRecord(&state);
        require(!nativeUiShouldBeHidden(owner), "an unclaimed native process cannot hide the stock UI");
        owner.useTestRecord(&state);
        require(nativeUiShouldBeHidden(owner), "healthy owner and live host can hide the stock UI at 100 percent");
        state.magnifierReady = 0;
        require(!nativeUiShouldBeHidden(owner), "bootstrap capability cannot hide unready Magnifier");
        state.magnifierReady = 1;
        state.controlEnabled = 0;
        require(!nativeUiShouldBeHidden(owner), "disabled Explorer control does not hide Magnifier");
        state.controlEnabled = 1;
        state.hideUi = 0;
        require(!nativeUiShouldBeHidden(owner), "explicit visible UI setting wins");
        state.hideUi = 1;
        state.heartbeat = static_cast<LONG64>(GetTickCount64() - 251);
        require(!nativeUiShouldBeHidden(owner), "expired Explorer heartbeat restores normal visibility");
        state.heartbeat = static_cast<LONG64>(GetTickCount64());
        state.shellPid = pid ^ 1;
        require(!nativeUiShouldBeHidden(owner), "an Explorer window owned by a different PID cannot hide Magnifier");
        state.shellPid = pid;
        state.magnifierPid = pid ^ 1;
        require(!nativeUiShouldBeHidden(owner), "a replaced native publisher cannot hide Magnifier");
        DestroyWindow(target);
        messageWindow.store(nullptr);
        hiding.store(previous);
    }
    {
        const auto edges = runtime::ZoomBorder::edges(RECT{-1600, -200, 0, 700});
        constexpr std::array<RECT, 4> expected{{
            {-1600, -200, 0, -195}, {-1600, 695, 0, 700},
            {-1600, -195, -1595, 695}, {-5, -195, 0, 695}}};
        require(EqualRect(&edges[0].bounds, &expected[0]), "unzoomed top border uses five physical pixels");
        require(EqualRect(&edges[1].bounds, &expected[1]), "bottom border spans to both corners");
        require(EqualRect(&edges[2].bounds, &expected[2]), "left edge avoids overlapping top and bottom");
        require(EqualRect(&edges[3].bounds, &expected[3]), "right edge supports negative monitor coordinates");
        using Color = runtime::ZoomBorder::Color;
        magnifier::applyBorderSetting(2);
        require(magnifier::borderAppearance.load() == runtime::ZoomBorder::Appearance{false, Color::Blue}, "blue menu border reaches the renderer");
        magnifier::applyBorderSetting(3);
        require(magnifier::borderAppearance.load().color == Color::Yellow, "yellow menu border reaches the renderer");
        magnifier::applyBorderSetting(0);
        require(magnifier::borderAppearance.load().hidden, "border off reaches the renderer");
        magnifier::applyBorderSetting(1);
        require(magnifier::borderAppearance.load() == runtime::ZoomBorder::Appearance{false, Color::Red}, "red menu border restores the renderer");
        bridge::Record border{};
        border.controlEnabled = 1; border.magnifierReady = 1;
        border.heartbeat = 2000; border.hostWindow = 1;
        require(!magnifier::wantsZoomBorder(border, 2000), "inactive mode has no border");
        border.zoomModeActive = 1;
        require(magnifier::wantsZoomBorder(border, 2000), "active mode shows the border regardless of zoom level");
        require(!magnifier::wantsZoomBorder(border, 2000, true) && border.zoomModeActive,
                "hiding the frame does not disarm the shared zoom mode");
        require(!magnifier::wantsZoomBorder(border, 2251), "expired host heartbeat removes the border");
        border.magnifierReady = 0;
        require(!magnifier::wantsZoomBorder(border, 2000), "unavailable native magnifier removes the border");
    }
    {
        using Border = runtime::ZoomBorder;
        const auto defaults = magnifier::borderAppearance.load();
        require(!defaults.hidden && defaults.color == Border::Color::Red, "existing installations default to a visible red border");
        require(Border::colorFromSetting(nullptr) == Border::Color::Red &&
                Border::colorFromSetting(L"") == Border::Color::Red &&
                Border::colorFromSetting(L"unrecognized") == Border::Color::Red,
                "missing or unrecognized border colors use the previous red default");
        require(Border::colorFromSetting(L"BLUE") == Border::Color::Blue &&
                Border::colorFromSetting(L"yellow") == Border::Color::Yellow,
                "the Windhawk palette accepts the configured blue and yellow values");
        require(Border::pixelColor(Border::Color::Red) == std::array{1.0f, 0.0f, 0.0f, 1.0f} &&
                Border::pixelColor(Border::Color::Blue) == std::array{0.0f, 140.0f / 255, 1.0f, 1.0f} &&
                Border::pixelColor(Border::Color::Yellow) == std::array{1.0f, 221.0f / 255, 0.0f, 1.0f},
                "the three choices give the expected vivid opaque colors");
    }
    {
        const auto checkFrame = [&](const RECT& screen, pinch::View view, bool monitorLocal = false) {
            const auto [left, top, right, bottom] = screen;
            const double originX = monitorLocal ? left : 0;
            const double originY = monitorLocal ? top : 0;
            const auto displayX = [&](double source) { return originX + (source - originX - view.x) * view.zoom; };
            const auto displayY = [&](double source) { return originY + (source - originY - view.y) * view.zoom; };
            const std::array<RECT, 4> pixels{{
                {left, top, right, top + 5}, {left, bottom - 5, right, bottom},
                {left, top + 5, left + 5, bottom - 5}, {right - 5, top + 5, right, bottom - 5}}};
            const auto edges = runtime::ZoomBorder::edges(screen, view, monitorLocal);
            constexpr RECT desktop{-1920, -320, 2560, 1440};
            for (std::size_t i = 0; i < edges.size(); ++i) {
                const auto& edge = edges[i];
                const auto& area = pixels[i];
                const auto& matrix = edge.transform;
                const double x = displayX(edge.bounds.left + static_cast<double>(matrix._31));
                const double y = displayY(edge.bounds.top + static_cast<double>(matrix._32));
                constexpr double epsilon = 0.001;
                require(std::abs(x - area.left) < epsilon && std::abs(y - area.top) < epsilon &&
                        std::abs(x + matrix._11 * view.zoom - area.right) < epsilon &&
                        std::abs(y + matrix._22 * view.zoom - area.bottom) < epsilon,
                        "fractional transforms keep all screen edges five physical pixels wide");
                require(matrix._31 >= 0 && matrix._32 >= 0 &&
                        matrix._31 + matrix._11 <= edge.bounds.right - edge.bounds.left + epsilon &&
                        matrix._32 + matrix._22 <= edge.bounds.bottom - edge.bounds.top + epsilon,
                        "the native strip keeps the entire fractional visual in its client bounds");
                const auto fixed = runtime::ZoomBorder::positionOnOverlay(edge, desktop);
                const double fixedX = displayX(desktop.left + static_cast<double>(fixed._31));
                const double fixedY = displayY(desktop.top + static_cast<double>(fixed._32));
                require(std::abs(fixedX - area.left) < 0.005 && std::abs(fixedY - area.top) < 0.005 &&
                        fixed._11 == matrix._11 && fixed._22 == matrix._22,
                        "a fixed virtual-desktop surface makes pan and scale independent of HWND movement");
            }
        };
        const RECT primary{0, 0, 2559, 1439};
        const RECT secondary{-1600, -173, 0, 727};
        for (double scale : {1.125, 1.5, 1.8, 2.0, 3.75, 7.25, 8.0, 16.0}) {
            checkFrame(primary, {scale, 426, 241});
            checkFrame(secondary, {scale, -351, -74});
        }
        checkFrame(primary, {4.94, 426, 241}, true);
        checkFrame(secondary, {1.8, 93, 37}, true);
        checkFrame(secondary, {16.0, 53, 12}, true);
        checkFrame(secondary, {}, true);
    }
    magnifier::mapping.useTestRecord(&state);
    magnifier::messageWindow.store(reinterpret_cast<HWND>(0x5678));
    magnifier::keyboardKillTimer = [](HWND, UINT_PTR) -> BOOL { return TRUE; };
    magnifier::keyboardKeyState = [](int) -> SHORT { return 0; };
    magnifier::getKeeper = keeper;
    magnifier::getOption = optionValue;
    magnifier::originalOption = cache;
    magnifier::setLevel = apply;
    magnifier::originalChange = direct;
    magnifier::originalZoomCommand = command;
    magnifier::originalMoveMouse = cursorWarp;
    magnifier::originalClipCursor = clipBackend;
    magnifier::nativeUi.store(reinterpret_cast<void*>(0x1000));
    magnifier::nativeSelf.store(reinterpret_cast<void*>(0x2000));
    state.controlEnabled = 1;
    state.magnifierReady = 1;
    state.maxZoomPercent = 1600;
    state.nativeLevel = 10000;
    magnifier::rendererThread.store(GetCurrentThreadId());
    magnifier::uiThread.store(GetCurrentThreadId());
    deliver(10100, 1);
    require(uiCalls == 1 && directWrites == 0 && percent == 101, "first pinch primes native tracking once above 100 percent");
    require(state.nativeLevel == 10100 && state.zoomRevision == 1, "priming publishes its actual target and requests one rebase");
    state.requestedLevel = 10040;
    state.requestedSequence = 2;
    state.requestRevision = 0;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(uiCalls == 1 && directWrites == 0 && state.nativeLevel == 10100, "pre-priming baseline cannot invert the next frame");
    deliver(12345, 3);
    require(directWrites == 1 && uiCalls == 1 && std::abs(lastFloat - 1.2345) < 0.00001,
            "intermediate frame uses one continuous native float update");
    require(state.nativeLevel == 12345 && state.appliedSequence == 3, "float target is published without integer quantization");
    deliver(12350, 4);
    require(directWrites == 2 && uiCalls == 1 && std::abs(lastFloat - 1.235) < 0.00001,
            "nearby fractional levels remain distinct");
    deliver(12350, 5);
    require(directWrites == 2 && uiCalls == 1 && state.appliedSequence == 5, "identical float target does not restart native work");
    require(persistedWrites == 0 && state.nativeCommands == 0, "pinch neither persists per-frame settings nor imitates keyboard commands");
    magnifier::option(nullptr, 14, 120, false);
    require(state.nativeCommands == 0 && state.zoomRevision == 1, "internal Windows option updates cannot rebase the pinch");
    magnifier::zoomCommand(nullptr, 0x800A);
    require(state.nativeCommands == 1 && state.nativeLevel == 22000 && state.zoomRevision == 2,
            "real native command publishes its target and rebases fingers");
    require(persistedWrites == 1, "real native commands keep their persistence behavior");
    state.requestRevision = 1;
    state.requestedSequence = 6;
    state.requestedLevel = 13000;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(directWrites == 2 && state.nativeLevel == 22000, "old touch baseline cannot overwrite a keyboard change");
    deliver(19000, 7);
    require(directWrites == 3 && uiCalls == 1, "touch resumes continuously after native keyboard command");
    state.controlEnabled = 0;
    deliver(15000, 8);
    require(directWrites == 3 && uiCalls == 1, "disabled controller cannot apply pending pinch work");
    state.pendingCommand = 3;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(uiCalls == 2 && directWrites == 3 && state.nativeLevel == 10000 && !magnifier::trackingInitialized.load(),
            "reset uses only native UI and clears tracking priming");
    state.controlEnabled = 1;
    deliver(10100, 9);
    require(uiCalls == 3 && directWrites == 3 && state.nativeLevel == 10100, "a later pinch primes once again without a second renderer write");
    magnifier::rendererThread.store(GetCurrentThreadId() + 1);
    deliver(14000, 10);
    require(uiCalls == 3 && directWrites == 3 && state.nativeError == ERROR_INVALID_THREAD_ID,
            "renderer is never called from an unexpected thread");
    magnifier::rendererThread.store(GetCurrentThreadId());
    deliver(14000, 11);
    require(directWrites == 4 && uiCalls == 3, "float updates recover on the correct thread");
    simulateReentrantClose = true;
    state.pendingCommand = 3;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(closeResult == 1 && magnifier::activeUpdates.load() == 0,
            "reentrant close reports an outstanding update before DLL unload");
    magnifier::stopping.store(true);
    deliver(18000, 12);
    require(uiCalls == 4 && directWrites == 4, "shutdown rejects later native messages");
    magnifier::stopping.store(false);
    state.enabled = 1;
    state.down = 1;
    state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    state.pinchFrameTime = state.heartbeat;
    magnifier::applyingPinch = true;
    magnifier::applyingTouchpadPinch = true;
    magnifier::moveMouse(nullptr, POINT{10, 20});
    require(cursorWarps == 1, "synchronous pinch omits Magnifier cursor injection");
    magnifier::applyingPinch = false;
    magnifier::applyingTouchpadPinch = false;
    state.enabled = 1;
    state.down = 1;
    state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    magnifier::moveMouse(nullptr, POINT{10, 20});
    require(cursorWarps == 1, "deferred cursor restoration is omitted while fingers remain down");
    magnifier::zoomCommand(nullptr, 0x800A);
    require(cursorWarps == 2, "native keyboard cursor behavior is preserved even while fingers remain down");
    state.down = 0;
    magnifier::moveMouse(nullptr, POINT{10, 20});
    require(cursorWarps == 3, "native cursor behavior resumes after lifting the fingers");
    state.down = 1;
    state.phase = static_cast<LONG>(pinch::Phase::Swipe);
    magnifier::moveMouse(nullptr, POINT{10, 20});
    require(cursorWarps == 4, "ordinary three-finger swipes are outside pointer protection");
    state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.heartbeat = 0;
    magnifier::moveMouse(nullptr, POINT{10, 20});
    require(cursorWarps == 5, "a stale host cannot block native pointer behavior");
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    state.pinchFrameTime = state.heartbeat - pinch::kPinchFrameTimeoutMs - 1;
    require(!magnifier::holdPointer(), "a live host with no recent pinch frame cannot interfere with pointer follow");
    magnifier::applyingPinch = true;
    magnifier::applyingTouchpadPinch = true;
    require(!magnifier::holdPointer(), "late pinch updates cannot restart pointer protection after a missing lift");
    magnifier::applyingPinch = false;
    magnifier::applyingTouchpadPinch = false;
    state.pinchFrameTime = state.heartbeat;
    magnifier::keepPointerStable.store(false);
    magnifier::moveMouse(nullptr, POINT{10, 20});
    require(cursorWarps == 6, "pointer protection can be disabled independently");
    // A rebuilding renderer is not a process exit and must not lock the reader.
    state.magnifierPid = static_cast<LONG>(GetCurrentProcessId());
    state.magnifierReady = 0;
    require(magnifier::mapping.magnifierProcessAlive() && !magnifier::mapping.magnifierAvailable(),
            "renderer unavailability is distinct from native process exit");
    state.magnifierReady = 1;
    require(magnifier::mapping.magnifierAvailable(), "rebuilt renderer becomes available without restarting the gesture host");
    const LONG revisionBefore = state.zoomRevision;
    magnifier::change(reinterpret_cast<void*>(0x2000), 2.4f, nullptr);
    require(state.nativeLevel == 24000 && state.zoomRevision != revisionBefore,
            "native renderer changes rebase touch even when keyboard bypasses UI hooks");
    magnifier::originalZoomCommand = rendererCommand;
    magnifier::zoomCommand(reinterpret_cast<void*>(0x2000), 0x800A);
    require(state.nativeLevel == 37000, "a stale options cache cannot overwrite the renderer's native keyboard target");
    magnifier::originalZoomCommand = command;
    magnifier::readTransform = readView;
    magnifier::moveTo = moveView;
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeViewportRestore | compatibility::NativeKeyboardObserver;
    state.gateCaps = compatibility::GateSwipe | compatibility::GateVisibility;
    state.normalInOverview = 1;
    state.controlEnabled = 1;
    state.pendingGestures = 0;
    state.shellMask = 1;
    state.shellRevision = 1;
    visibleView = {2.75, 123, 45};
    state.nativeLevel = 27500;
    require(magnifier::updateOverview() && magnifier::overviewSuspended.load() && visibleView.zoom == 1,
            "Task View temporarily shows the global desktop at 100 percent");
    require(state.overviewSavedLevel == 27500,
            "overview publishes the previous global zoom for all explicit input producers");
    const int enteredWrites = directWrites;
    state.pendingGestures = 1;
    magnifier::updateOverview();
    require(magnifier::overviewSuspended.load() && directWrites == enteredWrites && magnifier::overviewView->zoom == 2.75,
            "a new undecided gesture cannot restore zoom while Task View remains visible");
    state.pendingGestures = 0;
    state.shellMask = 3;
    state.shellRevision = 2;
    magnifier::updateOverview();
    require(directWrites == enteredWrites && magnifier::overviewView->zoom == 2.75,
            "nested desktop and Task View reasons never overwrite the saved view");
    state.requestedLevel = 45000; state.requestedSequence = 100;
    state.requestSource = static_cast<LONG>(bridge::InputSource::Pinch);
    state.requestInputRevision = state.inputRevision;
    state.requestRevision = state.zoomRevision - 1;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(visibleView.zoom == 1 && directWrites == enteredWrites,
            "overview remains at 100 percent while stale touch arrives");
    state.shellMask = 2;
    state.shellRevision = 3;
    magnifier::updateOverview();
    require(!magnifier::overviewSuspended.load() && visibleView.zoom == 2.75,
            "closing Task View restores zoom even while the static desktop remains raised");
    state.shellMask = 0;
    state.shellRevision = 4;
    magnifier::updateOverview();
    require(!magnifier::overviewSuspended.load() && visibleView.zoom == 2.75 && visibleView.x == 123 && visibleView.y == 45 && cameraMoves == 1 && restoredTarget,
            "desktop telemetry cannot replace the same global level and position");
    require(state.overviewSavedLevel == 0, "restoring the actual native view clears its published overview baseline");
    state.pendingGestures = 1;
    state.shellMask = 1;
    state.shellRevision = 5;
    const int beforeAmbiguous = directWrites;
    magnifier::updateOverview();
    require(directWrites == beforeAmbiguous && !magnifier::overviewSuspended.load(),
            "an undecided gesture cannot flash zoom through a provisional shell surface");
    state.shellMask = 0;
    state.pendingGestures = 0;
    magnifier::updateOverview();
    require(directWrites == beforeAmbiguous, "cancelling a provisional pinch leaves the global view untouched");
    magnifier::keepPointerStable.store(true);
    state.enabled = 1;
    state.down = 1;
    state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    state.pinchFrameTime = state.heartbeat;
    magnifier::applyingPinch = true;
    magnifier::applyingTouchpadPinch = true;
    const int releasesBefore = clipReleases;
    RECT limiting{1, 2, 3, 4};
    magnifier::clipCursor(&limiting);
    require(clipLimits == 0 && clipReleases == releasesBefore + 1,
            "slow pinch clipping cannot nudge the pointer into shrinking bounds");
    magnifier::applyingPinch = false;
    magnifier::applyingTouchpadPinch = false;
    state.enabled = 1;
    state.down = 1;
    state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    magnifier::clipCursor(&limiting);
    require(clipLimits == 0, "deferred clip updates are released while fingers remain down");
    { magnifier::NativeCommandScope commandScope; magnifier::clipCursor(&limiting); }
    require(clipLimits == 1, "native keyboard clipping is preserved during a pinch hold");
    state.down = 0;
    magnifier::clipCursor(&limiting);
    require(clipLimits == 2, "ordinary native cursor bounds resume after the pinch");
    magnifier::nativeUi.store(nullptr);
    magnifier::uiLevel(reinterpret_cast<void*>(0x1000), 150);
    require(magnifier::nativeUi.load() == reinterpret_cast<void*>(0x1000),
            "a native keyboard or UI command can recover a context injected after startup");
    magnifier::originalWheel = nativeWheel;
    state.hostWindow = 0x1234;
    state.wheelEnabled = 1; state.controlEnabled = 1; state.enabled = 1;
    state.heartbeat = static_cast<LONG64>(GetTickCount64()); state.shellMask = 0;
    state.inputRevision = 42;
    magnifier::wheel(reinterpret_cast<void*>(0x1000), -30);
    require(pinch::wheelDelta(state.wheelPacket) == -30 && pinch::wheelRevision(state.wheelPacket) == 42 && originalWheelCalls == 0,
            "native wheel stores signed high-resolution input without a second native zoom");
    state.winWheel = 1; state.wheelWindowSwitch = 1; state.mouseHooksReady = 0;
    state.wheelPacket = 0; state.windowWheelPacket = 0;
    magnifier::wheel(nullptr, -30);
    require(pinch::wheelDelta(state.wheelPacket) == -30 && !state.windowWheelPacket && originalWheelCalls == 0,
            "an unavailable Win mouse broker retains Ctrl Alt wheel zoom instead of stealing it for window switching");
    state.winWheel = 0; state.wheelWindowSwitch = 0;
    state.enabled = 0;
    magnifier::wheel(nullptr, 30);
    require(pinch::wheelDelta(state.wheelPacket) == 0 && originalWheelCalls == 0,
            "opposite native wheel deltas cancel before their render frame without duplicating zoom");
    state.enabled = 1; state.wheelEnabled = 0;
    magnifier::wheel(nullptr, 120);
    require(originalWheelCalls == 1 && pinch::wheelDelta(state.wheelPacket) == 0, "wheel opt-out restores native shortcut behavior");
    state.wheelEnabled = 1; state.hostWindow = 0;
    magnifier::wheel(nullptr, 120);
    require(originalWheelCalls == 2, "an absent host window preserves native behavior");
    state.hostWindow = 0x1234; state.heartbeat = static_cast<LONG64>(GetTickCount64() - 500);
    magnifier::wheel(nullptr, 120);
    require(originalWheelCalls == 3, "an unavailable host cannot swallow the native wheel shortcut");
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    const auto queuedBeforeOverview = state.wheelPacket;
    state.shellMask = 1; magnifier::wheel(nullptr, 120);
    require(state.wheelPacket != queuedBeforeOverview && state.overviewBypassed && originalWheelCalls == 3,
            "an explicit managed wheel event can override a pending overview without a duplicate native zoom");
    state.shellMask = 0;
    state.wheelActive = 1; state.down = 0;
    const int warpsBeforeWheel = cursorWarps, clipsBeforeWheel = clipLimits;
    magnifier::moveMouse(nullptr, POINT{10, 20}); magnifier::clipCursor(&limiting);
    require(cursorWarps == warpsBeforeWheel + 1 && clipLimits == clipsBeforeWheel + 1,
            "pending wheel zoom preserves current native pointer movements and clipping");
    magnifier::applyingPinch = true; // Internal apply, but not a physical pinch.
    magnifier::moveMouse(nullptr, POINT{10, 20}); magnifier::clipCursor(&limiting);
    magnifier::applyingPinch = false;
    require(cursorWarps == warpsBeforeWheel + 2 && clipLimits == clipsBeforeWheel + 2,
            "the internal wheel renderer follows the pointer without inheriting pinch protection");
    const LONG beforeWheelKey = state.inputRevision;
    magnifier::zoomCommand(reinterpret_cast<void*>(0x1000), 0x800A);
    require(state.inputRevision != beforeWheelKey && !state.wheelActive && cursorWarps == warpsBeforeWheel + 3,
            "native keyboard cancels pending wheel epoch and retains native pointer behavior");
    const LONG beforeExternal = state.inputRevision;
    const LONG beforeNativeTarget = state.nativeLevel;
    magnifier::change(reinterpret_cast<void*>(0x2000), 4.2f, nullptr);
    require(state.inputRevision == beforeExternal && state.nativeLevel == beforeNativeTarget,
            "an observed native command's asynchronous renderer frame is not another input or target");
    magnifier::originalUiWindowProc = windowBackend;
    magnifier::originalFullWindowProc = windowBackend;
    magnifier::windowData = existingObject;
    magnifier::nativeUi.store(nullptr); magnifier::nativeSelf.store(nullptr);
    magnifier::messageWindow.store(reinterpret_cast<HWND>(0x5678));
    visibleView = {2.731, 50, 60};
    const int writesBeforeRecovery = directWrites;
    require(magnifier::uiWindowProc(nullptr, WM_NULL, 0, 0) == 321 &&
            magnifier::nativeUi.load() == reinterpret_cast<void*>(0x6789),
            "a pre-existing UI window recovers its context without a synthetic zoom command");
    require(magnifier::fullWindowProc(nullptr, WM_NULL, 0, 0) == 321 &&
            magnifier::nativeSelf.load() == reinterpret_cast<void*>(0x6789) && state.magnifierReady && state.nativeLevel == 27310 &&
            directWrites == writesBeforeRecovery && visibleView.x == 50 && visibleView.y == 60,
            "a pre-existing renderer is adopted without rounding its factor or moving its viewport");
    const LONG recoveredEpoch = state.inputRevision;
    magnifier::fullWindowProc(nullptr, WM_NULL, 0, 0);
    require(state.inputRevision == recoveredEpoch, "repeated harmless window messages do not reset wheel or pinch motion");
    magnifier::messageWindow.store(reinterpret_cast<HWND>(0x5678));
    state.magnifierReady = 1; state.controlEnabled = 1;
    state.nativeLevel = 10000; percent = 100; visibleView = {1, 0, 0};
    magnifier::trackingInitialized.store(false); magnifier::nativeSelf.store(reinterpret_cast<void*>(0x2000));
    const int uiBeforeFine = uiCalls, writesBeforeFine = directWrites;
    deliver(10001, 500, bridge::InputSource::Wheel);
    require(uiCalls == uiBeforeFine + 1 && directWrites == writesBeforeFine + 1 && state.nativeLevel == 10001 &&
            std::abs(visibleView.zoom - 1.0001) < 0.000001 && percent == 100,
            "first tiny wheel delta primes native tracking once and delivers its fine target in the same UI turn");
    deliver(10002, 501, bridge::InputSource::Wheel);
    require(uiCalls == uiBeforeFine + 1 && directWrites == writesBeforeFine + 2 && state.nativeLevel == 10002,
            "a second tiny wheel delta does not prime native UI again");
    state.requestSource = static_cast<LONG>(bridge::InputSource::None);
    InterlockedExchange64(&state.wheelPacket, 0);
    for (int i=0; i<10000; ++i) bridge::enqueueWheel(&state, 1, state.inputRevision, 1000);
    require(pinch::wheelDelta(state.wheelPacket) == 10000, "producer burst preserves all fine deltas without posting per input");
    bridge::enqueueWheel(&state, -1, state.inputRevision, 1001);
    require(pinch::wheelDelta(state.wheelPacket) == 9999, "producer reversal keeps the net signed motion");
    const auto queued = state.wheelPacket;
    bridge::enqueueWheel(&state, 120, state.inputRevision - 1, 1002);
    require(state.wheelPacket == queued, "stale producer revision cannot enter the mailbox");
    bridge::enqueueWheel(&state, 30, state.inputRevision, 1303);
    require(pinch::wheelDelta(state.wheelPacket) == 30, "a new producer event cannot revive stale accumulated input");
    visibleView = {2.75, 20, 30}; state.shellMask = 1; state.overviewBypassed = 0;
    magnifier::updateOverview();
    require(magnifier::overviewSuspended.load(), "overview starts suspended before native keyboard override");
    const LONG nativeKeysBefore = state.nativeCommands;
    magnifier::zoomCommand(reinterpret_cast<void*>(0x6789), 0x800A);
    require(!magnifier::overviewSuspended.load() && state.nativeCommands > nativeKeysBefore && state.overviewBypassed,
            "an explicit native keyboard command cannot be swallowed by a stale overview signal");
    magnifier::updateOverview();
    require(!magnifier::overviewSuspended.load(), "overview cannot immediately recapture the keyboard override");
    state.shellMask = 0; magnifier::updateOverview();
    require(!state.overviewBypassed, "closing overview clears its temporary native-keyboard override");
    state.shellMask = 1; state.overviewBypassed = 0;
    const int writesBeforeQueuedOverview = directWrites;
    magnifier::zoomCommand(reinterpret_cast<void*>(0x6789), 0x800A);
    require(state.overviewBypassed, "explicit native key overrides even an overview suspension still pending in the worker");
    magnifier::updateOverview();
    require(!magnifier::overviewSuspended.load() && directWrites == writesBeforeQueuedOverview,
            "a queued overview update cannot undo a native keyboard command");
    state.shellMask = 0; magnifier::updateOverview();
    state.shellMask = 2; state.overviewBypassed = 0;
    const int writesOnStaticDesktop = directWrites;
    visibleView = {2.25, 45, 60}; state.nativeLevel = 22500;
    magnifier::updateOverview();
    require(!magnifier::overviewSuspended.load() && directWrites == writesOnStaticDesktop && visibleView.zoom == 2.25,
            "static desktop state does not suspend or reset its global zoom");

    const auto prepareCold = [&] {
        magnifier::releaseManagedTarget();
        state = {};
        state.controlEnabled = 1; state.maxZoomPercent = 1600; state.nativeLevel = 10000;
        magnifier::nativeUi.store(reinterpret_cast<void*>(0x1000));
        magnifier::nativeSelf.store(nullptr);
        magnifier::messageWindow.store(reinterpret_cast<HWND>(0x5678));
        magnifier::uiThread.store(GetCurrentThreadId()); magnifier::rendererThread.store(0);
        magnifier::uiControlReady.store(false); magnifier::uiPrimeBlocked.store(false);
        magnifier::trackingInitialized.store(false); magnifier::overviewSuspended.store(false);
        magnifier::overviewView.reset(); magnifier::stopping.store(false);
        magnifier::setLevel = apply; magnifier::originalChange = direct;
        currentMode = 2; percent = 100; visibleView = {1, 0, 0};
        captureRendererFromUi = false; simulateReentrantClose = false;
        deferUiRenderer = false;
        rejectUiLevel = false;
        uiCalls = directWrites = persistedWrites = nullRendererWrites = 0;
        lastFloat = 1;
    };
    prepareCold();
    state.controlEnabled = 0; state.windowsControlsOnly = 1; state.keyboardStep = 25;
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
    require(magnifier::readOption(reinterpret_cast<void*>(0x1000), 20) == 100,
            "Windows-only mode returns the native keyboard increment even if a custom value was cached");
    auto* passRenderer = reinterpret_cast<void*>(0x2000);
    magnifier::nativeSelf.store(passRenderer);
    magnifier::acceptManagedTarget(bridge::InputSource::Reset, 1);
    state.startAtNormal = 1;
    magnifier::change(passRenderer, 2.35f, nullptr);
    require(directWrites == 1 && std::abs(lastFloat - 2.35) < 0.00001 && !persistedWrites && state.nativeLevel == 23500,
            "a stale reset lease or old startup flag cannot block or normalize a native zoom change");
    state.pendingCommand = 3;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(directWrites == 1 && !uiCalls && !state.pendingCommand,
            "an already posted managed reset cannot change the native view after handoff");
    prepareCold();
    magnifier::useAuthoritativeUiLevel = true;
    state.enabled = 1; state.down = 1; state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    state.pinchFrameTime = state.heartbeat;
    // Per-monitor Magnifier can remain active without a classic renderer. Model a
    // UI that recomputes its viewport origin on every SetMagnificationLevel call.
    magnifier::setLevel = [](void* self, long value) {
        apply(self, value);
        visibleView.x = -100 * uiCalls;
        visibleView.y = 25 * uiCalls;
    };
    deliver(12500, 941);
    require(!magnifier::nativeSelf && uiCalls == 1 && visibleView.x == -100 && visibleView.y == 25,
            "per-monitor UI applied a real pinch change without a classic renderer");
    LONG stationarySequence = 941;
    for (const LONG target : {12500L, 12502L, 12498L, 12500L}) {
        deliver(target, ++stationarySequence);
        require(state.appliedSequence == stationarySequence && uiCalls == 1 && state.nativeLevel == 12500 && state.zoomRevision == 1 &&
                    visibleView.x == -100 && visibleView.y == 25,
                "translation at the same rendered pinch scale must preserve viewport offsets and skip the native setter");
    }
    deliver(13000, ++stationarySequence);
    require(state.appliedSequence == stationarySequence && state.nativeLevel == 13000 && uiCalls == 2,
            "a genuine change of pinch scale reaches the per-monitor UI immediately");
    prepareCold();
    magnifier::useAuthoritativeUiLevel = true;
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver |
                       compatibility::NativeViewportRestore | compatibility::NativeBootstrapWindows |
                       compatibility::NativeUiLevel;
    state.gateCaps = compatibility::GateVisibility;
    state.keyboardHoldMultiplier = 2;
    captureRendererFromUi = true;
    state.enabled = 1;
    state.phase = static_cast<LONG>(pinch::Phase::Pinch);
    state.down = 0; // Explorer received the lift before Magnifier consumed its final zoom target.
    state.heartbeat = static_cast<LONG64>(GetTickCount64());
    const int warpsAtLift = cursorWarps, clipsAtLift = clipLimits, releasesAtLift = clipReleases;
    magnifier::setLevel = applyWithCursorRestore;
    deliver(10050, 691);
    magnifier::setLevel = apply;
    require(cursorWarps == warpsAtLift && clipLimits == clipsAtLift && clipReleases == releasesAtLift,
            "a final queued pinch delivered after lift must not recapture the stationary pointer or change native clipping");
    magnifier::moveMouse(nullptr, POINT{30, 40});
    require(cursorWarps == warpsAtLift + 1, "native tracking resumes immediately outside the final pinch setter");
    require(previousUiPercent == 100 && percent == 101 && directWrites == 1 && persistedWrites == 0 &&
            state.requestedLevel == 10050 && state.nativeLevel == 10100 && state.appliedSequence == 691,
            "the authoritative UI primes from its original option and confirms its own integer level");
    require(!magnifier::keyboardHoldAvailable() && !magnifier::overviewAvailable(),
            "the authoritative UI preserves stock keyboard repeat and overview instead of driving the renderer directly");
    deferUiRenderer = true;
    deliver(14050, 692, bridge::InputSource::Wheel);
    deliver(11542, 693, bridge::InputSource::Wheel);
    require(previousUiPercent == 141 && percent == 115 && uiCalls == 3 && directWrites == 1 &&
            state.requestedLevel == 11542 && state.nativeLevel == 11500 && state.appliedSequence == 693,
            "wheel reversals use the stock UI with the exact latest mailbox goal intact");
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.15f, nullptr);
    require(directWrites == 2 && std::abs(visibleView.zoom - 1.15) < 0.00001 && state.appliedSequence == 693,
            "the authoritative UI can finish a deferred native renderer callback");
    rejectUiLevel = true;
    deliver(16000, 694);
    require(state.appliedSequence == 693 && state.nativeLevel == 11500 && state.nativeError == ERROR_RETRY,
            "an authoritative UI request is not confirmed if the active view ignores it");
    magnifier::useAuthoritativeUiLevel = false;
    prepareCold();
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
    magnifier::nativeSelf.store(reinterpret_cast<void*>(0x2000));
    magnifier::rendererThread.store(GetCurrentThreadId());
    deferUiRenderer = true;
    deliver(12500, 697);
    require(!state.down && uiCalls == 1 && directWrites == 1 && visibleView.zoom == 1.25 &&
            state.appliedSequence == 697 && magnifier::trackingInitialized,
            "a pinch released before a deferred integer prime completes starts tracking and renders before acknowledging");
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.25f, nullptr);
    require(directWrites == 1 && visibleView.zoom == 1.25,
            "the redundant stock callback cannot reset the already-installed tracking state");
    prepareCold();
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
    magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    magnifier::postRecoveredPrime = recordPrimeResume;
    primeResumes = 0;
    deferUiRenderer = true;
    deliver(12050, 698);
    require(!magnifier::nativeSelf && !state.appliedSequence && !primeResumes,
            "an incomplete bootstrap waits for the authentic renderer instead of polling or acknowledging");
    deliver(12650, 699); // A newer HID objective can coalesce before the UI accepts the first one.
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.21f, nullptr);
    require(!state.down && state.nativeLevel == 12100 && state.magnifierReady && magnifier::trackingInitialized && primeResumes == 1,
            "a genuine deferred renderer callback after finger lift publishes tracking and schedules one completion");
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(state.nativeLevel == 12650 && std::abs(visibleView.zoom - 1.265) < 0.00001 && state.appliedSequence == 699 &&
            state.currentSource == static_cast<LONG>(bridge::InputSource::Pinch) && uiCalls == 1 && primeResumes == 1,
            "deferred completion preserves the latest exact zoom and does not prime or schedule again");
    prepareCold();
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
    magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deferUiRenderer = true;
    deliver(12050, 698);
    InterlockedIncrement(&state.inputRevision);
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.21f, nullptr);
    require(state.nativeLevel == 12100 && state.magnifierReady && state.appliedSequence == 0 && primeResumes == 1,
            "renderer recovery exposes the visible factor without resuming a stale pinch objective");
    magnifier::postRecoveredPrime = PostMessageW;
    prepareCold();
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
    magnifier::nativeSelf.store(reinterpret_cast<void*>(0x2000));
    magnifier::rendererThread.store(GetCurrentThreadId());
    magnifier::trackingInitialized.store(true);
    state.nativeLevel = 20000; percent = 200; visibleView = {2, 37, 49};
    state.wheelActive = 1; state.requestedLevel = 30000; state.requestedSequence = 699;
    state.pendingCommand = 3; deferUiRenderer = true;
    const int warpsBeforeDeferredReset = cursorWarps;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(uiCalls == 1 && directWrites == 1 && visibleView.zoom == 1 && state.nativeLevel == 10000,
            "a reset synchronizes a deferred native UI renderer before acknowledging its queued wheel objective");
    require(!state.wheelActive && state.appliedSequence == 699 && !magnifier::trackingInitialized,
            "a deferred reset retires queued wheel ownership and its native tracking state");
    magnifier::change(reinterpret_cast<void*>(0x2000), 2.5f, nullptr);
    require(visibleView.zoom == 1 && directWrites == 1 && cursorWarps == warpsBeforeDeferredReset,
            "a deferred reset's previous wheel animation cannot magnify again or warp the pointer");
    const int releasesBeforeWheel = clipReleases;
    deliver(12510, 700, bridge::InputSource::Wheel);
    require(state.nativeLevel == 12510 && std::abs(visibleView.zoom - 1.251) < 0.00001 && state.appliedSequence == 700,
            "fresh wheel input can start zooming normally after a deferred-renderer reset");
    require(clipReleases == releasesBeforeWheel, "wheel zoom does not release native pointer bounds");

    prepareCold();
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
    captureRendererFromUi = true; magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deliver(10050, 701, bridge::InputSource::Wheel);
    state.wheelActive = 1;
    const LONG wheelEpoch = state.inputRevision, wheelZoomEpoch = state.zoomRevision;
    const int writesBeforeEcho = directWrites;
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.0001f, nullptr);
    require(directWrites == writesBeforeEcho && state.nativeLevel == 10050 &&
            state.inputRevision == wheelEpoch && state.zoomRevision == wheelZoomEpoch && state.wheelActive,
            "a delayed cold animation cannot reverse or cancel its acknowledged wheel target");
    deliver(10786, 702, bridge::InputSource::Wheel);
    state.wheelActive = 0;
    const int writesAfterWheel = directWrites;
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.005f, nullptr);
    require(directWrites == writesAfterWheel && state.nativeLevel == 10786 && state.appliedSequence == 702,
            "ending wheel input does not let its late native animation overwrite the last target");
    deliver(10500, 703, bridge::InputSource::Wheel);
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.0786f, nullptr);
    require(state.nativeLevel == 10500 && std::abs(visibleView.zoom - 1.05) < 0.00001,
            "reversing wheel direction replaces its lease without replaying the earlier forward animation");
    magnifier::originalZoomCommand = targetCommand;
    const LONG beforeNativeCommand = state.inputRevision;
    magnifier::zoomCommand(reinterpret_cast<void*>(0x1000), 0x800b);
    require(state.nativeLevel == 10000 && state.inputRevision == beforeNativeCommand + 1 &&
            !state.wheelActive && !magnifier::isManagedTargetEcho(reinterpret_cast<void*>(0x2000)),
            "an explicit native minus releases managed ownership and creates exactly one input epoch");
    const int beforeNativeAnimation = directWrites;
    const LONG nativeAnimationEpoch = state.inputRevision;
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.02f, nullptr);
    require(directWrites == beforeNativeAnimation + 1 && state.inputRevision == nativeAnimationEpoch && state.nativeLevel == 10000,
            "native animation remains forwarded without pretending its visible frame is another command");
    deliver(10000, 704, bridge::InputSource::Reset);
    const int resetWrites = directWrites;
    magnifier::change(reinterpret_cast<void*>(0x2000), 10.0f, nullptr);
    require(state.nativeLevel == 10000 && directWrites == resetWrites && state.currentSource == static_cast<LONG>(bridge::InputSource::Reset),
            "a reset at one hundred percent also rejects an older high-zoom callback");
    state.controlEnabled = 0;
    magnifier::change(reinterpret_cast<void*>(0x2000), 10.0f, nullptr);
    require(state.nativeLevel == 10000 && directWrites == resetWrites,
            "an explicit reset stays protected even when managed input is paused");
    state.controlEnabled = 1;
    InterlockedIncrement(&state.inputRevision);
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.03f, nullptr);
    require(directWrites == resetWrites + 1 && !magnifier::isManagedTargetEcho(reinterpret_cast<void*>(0x2000)),
            "a new source input epoch retires the previous lease instead of blocking native input forever");
    deliver(12000, 705, bridge::InputSource::Pinch);
    magnifier::change(reinterpret_cast<void*>(0x3000), 1.1f, nullptr);
    require(magnifier::nativeSelf == reinterpret_cast<void*>(0x3000) &&
            !magnifier::isManagedTargetEcho(reinterpret_cast<void*>(0x3000)),
            "a replacement renderer is adopted rather than suppressed by another object's lease");
    deliver(12500, 707, bridge::InputSource::Pinch);
    magnifier::option(reinterpret_cast<void*>(0x1000), 4, 3, false);
    require(!magnifier::managedTarget && !magnifier::nativeSelf,
            "a view mode change explicitly retires managed target ownership");
    magnifier::originalZoomCommand = command;
    prepareCold(); state.nativeCaps = compatibility::NativeCore;
    captureRendererFromUi = true; magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deliver(12000, 706, bridge::InputSource::Wheel);
    const LONG fallbackEpoch = state.inputRevision;
    const int fallbackWrites = directWrites;
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.1f, nullptr);
    require(directWrites == fallbackWrites + 1 && state.inputRevision != fallbackEpoch && state.nativeLevel == 11000,
            "without the native command observer managed suppression degrades to the original renderer fallback");

    prepareCold(); magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    require(state.magnifierReady && !magnifier::nativeSelf,
            "cold fullscreen UI accepts native control before any renderer callback");
    captureRendererFromUi = true; state.startAtNormal = 1;
    deliver(10010, 600, bridge::InputSource::Wheel);
    require(uiCalls == 1 && !nullRendererWrites && magnifier::nativeSelf == reinterpret_cast<void*>(0x2000),
            "cold tiny wheel primes UI once and captures its real fullscreen renderer");
    require(state.nativeLevel == 10010 && std::abs(lastFloat - 1.001) < 0.000001 && !state.startAtNormal,
            "cold normalization cannot swallow the first precise wheel target");
    require(!persistedWrites && state.appliedSequence == 600 && !state.nativeError,
            "cold target is acknowledged only after native delivery without registry writes");
    require(state.currentSource == static_cast<LONG>(bridge::InputSource::Wheel),
            "successful cold wheel delivery publishes its actor without relying on a previous pinch");
    deliver(12500, 601, bridge::InputSource::Wheel);
    require(uiCalls == 1 && std::abs(lastFloat - 1.25) < 0.000001,
            "later wheel updates retain the established continuous float renderer path");
    prepareCold(); captureRendererFromUi = true; magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deliver(10010, 610);
    require(uiCalls == 1 && state.nativeLevel == 10010 && magnifier::trackingInitialized &&
            std::abs(visibleView.zoom - 1.001) < 0.000001,
            "cold pinch uses native tracking priming while retaining its precise first target");
    require(state.currentSource == static_cast<LONG>(bridge::InputSource::Pinch),
            "cold pinch owns its first successful native objective");
    prepareCold(); magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deliver(12000, 620);
    require(uiCalls == 1 && !directWrites && !nullRendererWrites && !state.magnifierReady && state.nativeError == ERROR_RETRY,
            "a cold UI without renderer capture fails closed without dereferencing a null object");
    require(state.appliedSequence == 0, "failed cold prime leaves its sequence unacknowledged");
    magnifier::ensureUi(reinterpret_cast<void*>(0x1000)); deliver(12500, 621);
    require(uiCalls == 1 && !state.appliedSequence && !state.magnifierReady,
            "harmless UI rediscovery and pending messages never create an infinite prime retry loop");
    magnifier::change(reinterpret_cast<void*>(0x2000), 1.2f, nullptr);
    require(state.magnifierReady && !magnifier::uiPrimeBlocked && !state.nativeError,
            "a later genuine renderer callback recovers readiness after the first cold prime");
    prepareCold(); currentMode = 3; magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deliver(12000, 630);
    require(!state.magnifierReady && !uiCalls && !directWrites && state.nativeError == ERROR_NOT_SUPPORTED,
            "Lens mode cannot advertise fullscreen readiness or receive a replacement transform");
    prepareCold(); magnifier::ensureUi(reinterpret_cast<void*>(0x1000)); currentMode = 1;
    magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    require(!state.magnifierReady, "existing UI endpoint is revalidated when the native mode becomes docked");
    currentMode = 2; magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    require(state.magnifierReady, "returning to fullscreen permits a fresh owner-thread UI prime");
    prepareCold(); magnifier::ensureUi(reinterpret_cast<void*>(0x1000)); state.pendingCommand = 3;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(uiCalls == 1 && percent == 100 && !nullRendererWrites && !state.nativeError,
            "native UI reset at cold 100 percent is safe without a fullscreen renderer");
    require(state.currentSource == static_cast<LONG>(bridge::InputSource::Reset),
            "explicit reset publishes a reset actor even without a fullscreen renderer");
    prepareCold(); magnifier::uiThread.store(GetCurrentThreadId() + 1); deliver(12000, 640);
    require(!uiCalls && !directWrites && state.nativeError == ERROR_INVALID_THREAD_ID,
            "cold UI priming cannot execute from a foreign thread");
    prepareCold(); magnifier::nativeSelf.store(reinterpret_cast<void*>(0x2000));
    magnifier::rendererThread.store(GetCurrentThreadId() + 1); deliver(12000, 650);
    require(!uiCalls && !directWrites && state.nativeError == ERROR_INVALID_THREAD_ID,
            "a captured foreign renderer is never used as a bootstrap shortcut");
    prepareCold(); captureRendererFromUi = true; magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
    deliver(27500, 700);
    state.nativeCaps = compatibility::NativeCore | compatibility::NativeViewportRestore | compatibility::NativeKeyboardObserver;
    state.gateCaps = compatibility::GateSwipe | compatibility::GateVisibility;
    state.normalInOverview = 1; state.pendingGestures = 0; state.shellMask = 1;
    visibleView = {2.75, 123, 45};
    magnifier::updateOverview();
    require(magnifier::overviewSuspended && state.overviewSavedLevel == 27500 && visibleView.zoom == 1,
            "manual-override fixture starts with one saved global view and native 100-percent overview");
    state.currentSource = static_cast<LONG>(bridge::InputSource::Keyboard);
    const int beforeStaleEpoch = directWrites;
    state.requestedLevel = 45000; state.requestedSequence = 701;
    state.requestSource = static_cast<LONG>(bridge::InputSource::Pinch);
    state.requestRevision = state.zoomRevision; state.requestInputRevision = state.inputRevision - 1;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(magnifier::overviewSuspended && state.overviewSavedLevel == 27500 && directWrites == beforeStaleEpoch &&
            state.currentSource == static_cast<LONG>(bridge::InputSource::Keyboard),
            "an old input epoch cannot dismiss overview or steal the newer actor despite matching zoom revision");
    deliver(31000, 702);
    require(!magnifier::overviewSuspended && state.overviewBypassed && state.nativeLevel == 31000 &&
            std::abs(visibleView.zoom - 3.1) < 0.000001 && state.appliedSequence == 702,
            "fresh pinch overrides overview and survives epochs advanced by restoring its saved baseline");
    require(state.overviewSavedLevel == 0 && state.currentSource == static_cast<LONG>(bridge::InputSource::Pinch) &&
            visibleView.x == 123 && visibleView.y == 45,
            "manual pinch retains global viewport position and publishes its actor after the restore");
    state.overviewBypassed = 0; visibleView = {2.5, 78, 90}; state.nativeLevel = 25000;
    magnifier::updateOverview();
    require(magnifier::overviewSuspended && state.overviewSavedLevel == 25000,
            "a later overview can save a newer global view");
    const int cameraBeforeExplicitReset = cameraMoves;
    state.pendingCommand = 3;
    magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
    require(!magnifier::overviewSuspended && !state.overviewSavedLevel && state.nativeLevel == 10000 && visibleView.zoom == 1 &&
            cameraMoves == cameraBeforeExplicitReset && state.currentSource == static_cast<LONG>(bridge::InputSource::Reset),
            "explicit reset cancels the temporary overview without flashing back to its old magnified camera");
    state.overviewBypassed = 0; visibleView = {2.5, 78, 90}; state.nativeLevel = 25000;
    magnifier::updateOverview();
    state.wheelActive = 1;
    const LONG managedWheelEpoch = state.inputRevision;
    deliver(30000, 703, bridge::InputSource::Wheel);
    require(!magnifier::overviewSuspended && state.inputRevision == managedWheelEpoch && state.wheelActive && state.nativeLevel == 30000,
            "a validated managed wheel objective restores overview without cancelling its own trajectory epoch");
    deliver(32000, 704, bridge::InputSource::Wheel);
    require(state.inputRevision == managedWheelEpoch && state.nativeLevel == 32000 &&
            state.currentSource == static_cast<LONG>(bridge::InputSource::Wheel),
            "the second managed wheel frame continues after overview restoration");
    state.overviewBypassed = 0; visibleView = {3.2, 78, 90}; state.nativeLevel = 32000;
    magnifier::updateOverview();
    const LONG automaticRestoreEpoch = state.inputRevision;
    state.wheelActive = 1; state.shellMask = 0;
    magnifier::updateOverview();
    require(state.inputRevision != automaticRestoreEpoch && !state.wheelActive,
            "automatic shell restoration still invalidates earlier managed trajectories");

    magnifier::originalRegisterReadPoint = nativeReadPoint;
    magnifier::originalReadPointRegistry = nativeReadRegistry;
    magnifier::originalReadPointDefault = nativeReadDefault;
    void* const focusObject = reinterpret_cast<void*>(0x9876);
    state.disableReading = 1; magnifier::readingHooksReady.store(true);
    magnifier::registerReadPoint(focusObject);
    require(!nativeReadPointCalls && !magnifier::readPointRegistry(focusObject) && !magnifier::readPointDefault(focusObject) &&
            !nativeReadRegistryCalls && !nativeReadDefaultCalls,
            "enabled read-from-point suppression never arms capture or asks Windows to replace the cursor");
    state.disableReading = 0;
    magnifier::registerReadPoint(focusObject);
    require(nativeReadPointCalls == 1 && !magnifier::readPointRegistry(focusObject) && magnifier::readPointDefault(focusObject) &&
            nativeReadRegistryCalls == 1 && nativeReadDefaultCalls == 1 && readingObject == focusObject,
            "turning the setting off forwards native reading calls, return values and object pointers unchanged");
    state.disableReading = 1; magnifier::readingHooksReady.store(false);
    magnifier::registerReadPoint(focusObject);
    require(nativeReadPointCalls == 2 && magnifier::readPointDefault(focusObject) && nativeReadDefaultCalls == 2,
            "an absent or incomplete optional group preserves native reading behavior");
    magnifier::readingHooksReady.store(true); magnifier::stopping.store(true);
    magnifier::registerReadPoint(focusObject);
    require(nativeReadPointCalls == 3 && magnifier::readPointDefault(focusObject),
            "unloading returns control to native reading without restoring bindings or replacing cursors");
    magnifier::stopping.store(false);
    const LONG commandsBeforeReadingGuard = state.nativeCommands;
    magnifier::zoomCommand(reinterpret_cast<void*>(0x1000), 0x800a);
    require(state.nativeCommands > commandsBeforeReadingGuard,
            "reading suppression does not intercept native zoom commands");
    magnifier::readingHooksReady.store(false);
    std::array<void*, 3> readingTargets{};
    require(!magnifier::resolveReadingTargets(nullptr, readingTargets), "missing optional reading image fails closed without hooks");
    const auto& readingProfile = binary_profiles::profiles[0];
    constexpr binary_profiles::Identity updatedMagnify{{0xc5,0x46,0x12,0xd6,0x1f,0x4c,0x82,0xa8,
        0x21,0x05,0xd4,0x0b,0xd8,0xf3,0x63,0xde}, 1, 0x14c000, 0x88b3d475};
    std::vector<BYTE> readingImage(updatedMagnify.imageSize);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(readingImage.data());
    dos->e_magic = IMAGE_DOS_SIGNATURE; dos->e_lfanew = 0x80;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(readingImage.data() + dos->e_lfanew);
    nt->Signature = IMAGE_NT_SIGNATURE; nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    nt->FileHeader.NumberOfSections = 1; nt->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER64);
    nt->FileHeader.TimeDateStamp = readingProfile.identity.timestamp;
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt->OptionalHeader.SizeOfImage = readingProfile.identity.imageSize; nt->OptionalHeader.SizeOfHeaders = 0x1000;
    nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG] = {0x100000, sizeof(IMAGE_DEBUG_DIRECTORY)};
    auto* section = IMAGE_FIRST_SECTION(nt);
    section->VirtualAddress = 0x1000; section->Misc.VirtualSize = 0xc0000; section->Characteristics = IMAGE_SCN_MEM_EXECUTE;
    auto* debug = reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(readingImage.data() + 0x100000);
    debug->Type = IMAGE_DEBUG_TYPE_CODEVIEW; debug->SizeOfData = 24; debug->AddressOfRawData = 0x100080;
    auto* codeView = readingImage.data() + 0x100080;
    std::memcpy(codeView, "RSDS", 4);
    std::copy(readingProfile.identity.guid.begin(), readingProfile.identity.guid.end(), codeView + 4);
    std::memcpy(codeView + 20, &readingProfile.identity.age, sizeof(DWORD));
    const auto readingModule = reinterpret_cast<HMODULE>(readingImage.data());
    require(magnifier::resolveReadingTargets(readingModule, readingTargets) && readingTargets[0] && readingTargets[1] && readingTargets[2],
            "reading entrypoints require the exact PDB and PE identity plus executable addresses");
    ++codeView[20];
    require(!magnifier::resolveReadingTargets(readingModule, readingTargets) && !readingTargets[0] && !readingTargets[1] && !readingTargets[2],
            "a changed reading ABI identity cannot silently reuse the private offsets");
    --codeView[20]; section->VirtualAddress = 0x72840; section->Misc.VirtualSize = 0x10;
    require(!magnifier::resolveReadingTargets(readingModule, readingTargets) && !readingTargets[0],
            "a partial optional reading group never activates capture-only or cursor-only interception");
    section->VirtualAddress = 0x1000; section->Misc.VirtualSize = 0xee000;
    nt->OptionalHeader.SizeOfImage = updatedMagnify.imageSize;
    std::copy(updatedMagnify.guid.begin(), updatedMagnify.guid.end(), codeView + 4);
    require(!magnifier::resolveReadingTargets(readingModule, readingTargets) && !readingTargets[0],
            "the new CodeView entry alone cannot admit a different image");
    nt->FileHeader.TimeDateStamp = updatedMagnify.timestamp;
    require(magnifier::resolveReadingTargets(readingModule, readingTargets) &&
            readingTargets == std::array<void*, 3>{readingImage.data() + 0x76190, readingImage.data() + 0x8fdac,
                                                     readingImage.data() + 0x8fe6c},
            "the updated Magnify image uses its own independent read-from-point entries");
    void* updatedTargets[12]{};
    require(binary_profiles::resolve(readingModule, binary_profiles::Kind::Magnifier, updatedTargets, 12) &&
            updatedTargets[10] == readingImage.data() + 0x58b20 && updatedTargets[11] == readingImage.data() + 0x2b460,
            "the updated Magnify image restores both verified window-procedure targets");
    currentMode = 3; state.winWheel = 1; state.wheelWindowSwitch = 1;
    InterlockedExchange64(&state.windowWheelPacket, 0);
    const int wheelBeforeLens = originalWheelCalls;
    magnifier::wheel(reinterpret_cast<void*>(0x1000), 120);
    require(state.nativeViewMode == 3 && originalWheelCalls == wheelBeforeLens + 1 && !state.windowWheelPacket,
            "native Lens wheel zoom is preserved instead of becoming a window-switch action");
    magnifier::uiThread.store(GetCurrentThreadId()); magnifier::rendererThread.store(GetCurrentThreadId());
    magnifier::messageWindow.store(nullptr);
    {
        // Two injected Magnify.exe processes share the same protocol, but only
        // the one selected by native Windows to own the UI may publish into it.
        bridge::Record shared{};
        shared.magnifierPid = 31316; shared.magnifierReady = 1;
        shared.nativeCaps = 127; shared.nativeLevel = 27500;
        shared.controlEnabled = 1; shared.wheelEnabled = 1; shared.enabled = 1;
        shared.hideUi = 1; shared.keyboardStep = 20; shared.keyboardHoldMultiplier = 2;
        shared.maxZoomPercent = 1600; shared.startAtNormal = 1;
        shared.requestedSequence = 123; shared.appliedSequence = 120; shared.pendingCommand = 3;
        shared.requestedLevel = 32000; shared.currentSource = static_cast<LONG>(bridge::InputSource::Wheel);
        shared.inputRevision = 11; shared.zoomRevision = 22; shared.nativeCommands = 55; shared.wheelEvents = 99;
        std::array<BYTE, sizeof(shared)> unchanged{};
        std::memcpy(unchanged.data(), &shared, sizeof(shared));
        magnifier::NativeMapping relay;
        relay.useStagedTestRecord(&shared);
        relay.get()->magnifierReady = 0; relay.get()->nativeCaps = 0;
        relay.get()->nativeLevel = 10000; relay.get()->nativeError = ERROR_NOT_SUPPORTED;
        relay.get()->appliedSequence = 999; relay.get()->inputRevision = 999;
        require(!relay.get()->controlEnabled && !relay.get()->wheelEnabled && !relay.get()->enabled && relay.get()->startAtNormal == 1,
                "staging keeps startup preferences but disables every managed input before UI ownership");
        require(!relay.claimStagedTestRecord(4628, false, true) && !relay.claimStagedTestRecord(4628, true, false),
                "an injected relay cannot claim without both authentic UI proof and an exclusive process lease");
        relay.retire(true);
        require(std::memcmp(unchanged.data(), &shared, sizeof(shared)) == 0,
                "relay initialization, failed claim and teardown cannot change any byte of the real owner's protocol");

        magnifier::NativeMapping firstCandidate, actualUi;
        firstCandidate.useStagedTestRecord(&shared); actualUi.useStagedTestRecord(&shared);
        firstCandidate.get()->nativeCaps = 0; firstCandidate.get()->resolverReasonNative = ERROR_NOT_SUPPORTED;
        actualUi.get()->nativeCaps = 127; actualUi.get()->resolverModeNative = 1; actualUi.get()->nativeLevel = 12500;
        actualUi.get()->startAtNormal = 0; // Already honored by this UI's initial native renderer callback.
        require(actualUi.claimStagedTestRecord(7777, true, true),
                "the actual UI can win a cold concurrent startup even when another process initialized first");
        actualUi.get()->magnifierReady = 1;
        firstCandidate.retire(true);
        require(shared.magnifierPid == 7777 && shared.magnifierReady && shared.nativeCaps == 127 && shared.nativeLevel == 12500,
                "the first initialized process dying as a relay cannot invalidate the actual UI owner");
        require(shared.requestedSequence == 123 && shared.appliedSequence == 120 && shared.pendingCommand == 3 &&
                shared.controlEnabled && shared.wheelEnabled && shared.keyboardStep == 20 && shared.nativeCommands == 55 && shared.wheelEvents == 99,
                "claim copies only native metadata and preserves host settings, pending objectives and accumulated statistics");
        require(shared.inputRevision == 12 && shared.zoomRevision == 23 && !shared.startAtNormal,
                "only the real claim advances lifecycle epochs once and consumes its own staged startup normalization");
        shared.magnifierPid = 4628;
        actualUi.reaffirmPid();
        require(shared.magnifierPid == 7777 && shared.magnifierReady,
                "the authenticated UI publisher repairs a stale relay PID without changing its visible view");
        actualUi.retire(true);
        magnifier::NativeMapping newerUi;
        newerUi.useStagedTestRecord(&shared); newerUi.get()->nativeCaps = 127;
        newerUi.claimStagedTestRecord(8888, true, true); newerUi.get()->magnifierReady = 1;
        actualUi.get()->nativeCaps = 0; actualUi.get()->magnifierReady = 0; actualUi.retire(true);
        require(shared.magnifierPid == 8888 && shared.magnifierReady && shared.nativeCaps == 127,
                "a retired publisher's late callback and repeated teardown cannot clear a newer UI owner");
        newerUi.retire(true);

        magnifier::NativeMapping unsupportedUi, unsupportedRelay;
        unsupportedUi.useStagedTestRecord(&shared); unsupportedRelay.useStagedTestRecord(&shared);
        unsupportedUi.get()->nativeCaps = 0; unsupportedUi.get()->resolverReasonNative = ERROR_NOT_SUPPORTED;
        unsupportedUi.get()->nativeError = ERROR_NOT_SUPPORTED;
        require(unsupportedUi.claimStagedTestRecord(9999, true, true) && shared.magnifierPid == 9999 && !shared.magnifierReady &&
                !shared.nativeCaps && shared.nativeError == ERROR_NOT_SUPPORTED,
                "an unsupported image publishes its native fallback only after authentic UI ownership");
        std::memcpy(unchanged.data(), &shared, sizeof(shared));
        unsupportedRelay.get()->nativeError = ERROR_NOT_SUPPORTED; unsupportedRelay.retire(true);
        require(std::memcmp(unchanged.data(), &shared, sizeof(shared)) == 0,
                "an unsupported relay cannot overwrite even the fallback owner's state");
        unsupportedUi.retire(true);
    }
    {
        bridge::Record shared{};
        shared.magnifierPid = 31316; shared.magnifierReady = 1; shared.nativeCaps = 127;
        shared.nativeLevel = 27500; shared.appliedSequence = 12; shared.requestedSequence = 14;
        std::array<BYTE, sizeof(shared)> unchanged{};
        std::memcpy(unchanged.data(), &shared, sizeof(shared));
        magnifier::mapping.useStagedTestRecord(&shared);
        magnifier::stopping.store(false); magnifier::afterInitComplete.store(false); magnifier::ownerWorkerStarted.store(false);
        magnifier::ownerWorkerStartCount = 0; magnifier::available = true;
        magnifier::afterInit();
        require(!magnifier::ownerWorkerStartCount && std::memcmp(unchanged.data(), &shared, sizeof(shared)) == 0,
                "relay afterInit neither publishes a PID nor starts a worker which could consume the owner's wake event");
        magnifier::stop();
        require(std::memcmp(unchanged.data(), &shared, sizeof(shared)) == 0,
                "the production relay stop path leaves PID, readiness, zoom, acknowledgments and epochs unchanged");
        magnifier::stopping.store(false); magnifier::afterInitComplete.store(false); magnifier::ownerWorkerStarted.store(false);
        magnifier::mapping.useStagedTestRecord(&shared);
        magnifier::mapping.get()->nativeCaps = 127;
        magnifier::mapping.claimStagedTestRecord(GetCurrentProcessId(), true, true);
        magnifier::nativeSelf.store(reinterpret_cast<void*>(0x2000));
        const LONG sequenceBeforeAfterInit = shared.appliedSequence;
        const LONG epochBeforeAfterInit = shared.inputRevision;
        magnifier::activateNativeOwner();
        require(magnifier::ownerWorkerStartCount == 0, "UI claim before afterInit cannot start a worker prematurely");
        magnifier::afterInit(); magnifier::afterInit();
        require(magnifier::ownerWorkerStartCount == 1 && shared.appliedSequence == sequenceBeforeAfterInit &&
                shared.inputRevision == epochBeforeAfterInit && magnifier::nativeSelf == reinterpret_cast<void*>(0x2000),
                "afterInit starts the claimed UI worker once without resetting its captured renderer or pending protocol");
        magnifier::mapping.retire(true);
        magnifier::mapping.useTestRecord(&state);
        magnifier::stopping.store(false); magnifier::afterInitComplete.store(false); magnifier::ownerWorkerStarted.store(false);
        magnifier::available = false;
    }
    {
        const auto renderer = reinterpret_cast<void*>(0x2000);
        magnifier::nativeUi.store(reinterpret_cast<void*>(0x1000));
        magnifier::nativeSelf.store(renderer);
        magnifier::messageWindow.store(reinterpret_cast<HWND>(0x1234));
        magnifier::uiThread.store(GetCurrentThreadId());
        magnifier::rendererThread.store(GetCurrentThreadId());
        magnifier::trackingInitialized.store(true);
        magnifier::uiPrimeBlocked.store(false);
        state.controlEnabled = 1; state.nativeCaps = compatibility::NativeCore | compatibility::NativeKeyboardObserver;
        state.maxZoomPercent = 1600; state.nativeLevel = 20000;
        state.appliedSequence = 900; state.inputRevision = 130; state.zoomRevision = 140;
        state.pendingCommand = 0; state.down = 0; currentMode = 2; visibleView = {2, 0, 0};
        magnifier::acceptManagedTarget(bridge::InputSource::Wheel, 2);
        const int writesBefore = directWrites;
        modeReadProbe = [] {
            state.requestWriting = 1;
            state.down = 1; state.phase = static_cast<LONG>(pinch::Phase::Pinch);
            InterlockedIncrement(&state.inputRevision);
            state.requestInputRevision = state.inputRevision;
            state.requestRevision = state.zoomRevision;
            state.requestSource = static_cast<LONG>(bridge::InputSource::Pinch);
            state.requestedLevel = 21500;
            InterlockedIncrement(&state.requestedSequence);
            state.requestWriting = 0;
        };
        deliver(33000, 901, bridge::InputSource::Wheel);
        require(directWrites == writesBefore && state.appliedSequence == 900 && state.requestedSequence == 902,
                "a pinch superseding the IPC wheel request during a native query cannot render or acknowledge a mixed request");
        magnifier::change(renderer, 3.3f, nullptr);
        require(directWrites == writesBefore && visibleView.zoom == 2,
                "the previous wheel animation cannot jump the view between pinch classification and its first native request");
        magnifier::messages(nullptr, magnifier::updateMessage, 0, 0);
        require(directWrites == writesBefore + 1 && state.appliedSequence == 902 && state.nativeLevel == 21500 &&
                state.currentSource == static_cast<LONG>(bridge::InputSource::Pinch),
                "the surviving pinch request applies once with the newest input epoch and source");
        state.requestWriting = 1;
        deliver(23000, 903);
        require(state.appliedSequence == 902 && state.nativeLevel == 21500,
                "the native reader never consumes partially published request fields");
        LONG last = 902, lastCommand = state.syncRequest;
        const auto postWorkerUpdate = [&] {
            magnifier::postNativeUpdate(state, magnifier::messageWindow.load(), last, lastCommand, dispatchWorkerUpdate);
        };
        postWorkerUpdate();
        require(workerUpdates == 0 && last == 902,
                "the worker does not mark a sequence as posted while its fields are still being written");
        state.requestWriting = 0;
        postWorkerUpdate(); postWorkerUpdate();
        require(workerUpdates == 1 && last == 903 && state.appliedSequence == 903 && state.nativeLevel == 23000,
                "the next worker wake delivers the committed request exactly once");
        state.down = 0; // The previous pinch ends.
        state.down = 1; // A new pinch takes the next input epoch.
        InterlockedIncrement(&state.inputRevision);
        const int beforeSecondPinch = directWrites;
        magnifier::change(renderer, 1.9f, nullptr);
        require(directWrites == beforeSecondPinch && state.nativeLevel == 23000,
                "a second pinch keeps the former pinch's delayed native callback from zooming backward during takeover");
        deliver(10000, 904, bridge::InputSource::PinchWheel);
        require(state.appliedSequence == 904 && state.nativeLevel == 10000 &&
                state.currentSource == static_cast<LONG>(bridge::InputSource::PinchWheel),
                "native recognizer ownership acknowledges a wheel-driven floor without discarding its origin");
        last = 904;
        state.requestWriting = 1;
        state.requestedSequence = 905;
        state.pendingCommand = 3;
        InterlockedIncrement(&state.syncRequest);
        postWorkerUpdate();
        require(workerUpdates == 2 && state.pendingCommand == 0 && last == 904 && lastCommand == state.syncRequest &&
                state.currentSource == static_cast<LONG>(bridge::InputSource::Reset),
                "a synchronized reset keeps its priority without marking an unfinished level as posted");
        state.requestWriting = 0;
    }
    {
        // Runtime ABI checks: per-monitor auto-promotion, registry save guard,
        // verifiedUiWindowData guard, and validOptionsKeeper fail-closed bounds.
        double monitorScale = 1.0;
        static double* activeMonitorScale = nullptr;
        activeMonitorScale = &monitorScale;
        const auto mockMonitorRead = [](HMONITOR, double* scale, int* x, int* y) -> BOOL {
            *scale = *activeMonitorScale; *x = 0; *y = 0; return TRUE;
        };
        const auto origReadTransform = magnifier::readTransform;
        const auto origReadMonitor = magnifier::readMonitorTransform;
        const auto origGetOption = magnifier::getOption;
        const auto origSavePerMonitor = magnifier::originalSavePerMonitor;
        static int perMonitorSaves = 0;
        perMonitorSaves = 0;
        magnifier::originalSavePerMonitor = [](const void*) { ++perMonitorSaves; };
        magnifier::readTransform = readView;
        magnifier::readMonitorTransform = mockMonitorRead;

        // 1. Dynamic attach promotion when classic readTransform stays 1.0 but active monitor is 2.40.
        prepareCold();
        magnifier::useAuthoritativeUiLevel = false;
        magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
        magnifier::uiControlReady.store(false);
        visibleView = {1.0, 0, 0};
        monitorScale = 2.4;
        require(magnifier::refreshControlReady() && magnifier::useAuthoritativeUiLevel &&
                (state.nativeCaps & compatibility::NativeUiLevel) && state.nativeLevel == 24000,
                "attaching to an already per-monitor zoomed desktop auto-promotes authoritative UI level");

        // 2. Dynamic cold-prime promotion on an unprofiled build when setLevel updates monitorScale > 1.
        prepareCold();
        magnifier::useAuthoritativeUiLevel = false;
        visibleView = {1.0, 0, 0};
        monitorScale = 1.0;
        magnifier::setLevel = [](void* self, long value) {
            apply(self, value);
            *activeMonitorScale = value / 100.0;
            visibleView.zoom = 1.0; // Global sensor remains at 1.0 in per-monitor mode.
        };
        deliver(12500, 910);
        require(magnifier::useAuthoritativeUiLevel && (state.nativeCaps & compatibility::NativeUiLevel) &&
                state.nativeLevel == 12500 && state.appliedSequence == 910,
                "first cold prime auto-promotes per-monitor mode when only the active monitor scales");
        magnifier::setLevel = apply;

        // 3. savePerMonitorRegistry suppresses registry writes during applyingPinch.
        magnifier::applyingPinch = true;
        magnifier::savePerMonitorRegistry(reinterpret_cast<const void*>(0x1000));
        magnifier::applyingPinch = false;
        require(perMonitorSaves == 0, "per-monitor registry save is skipped during managed pinch/wheel frames");
        magnifier::savePerMonitorRegistry(reinterpret_cast<const void*>(0x1000));
        require(perMonitorSaves == 1, "native per-monitor commands still persist registry settings");

        // 4. verifiedUiWindowData = false skips GWLP_USERDATA recovery while keeping HotkeyContext.
        magnifier::originalUiWindowProc = windowBackend;
        magnifier::windowData = existingObject;
        magnifier::nativeUi.store(nullptr);
        magnifier::verifiedUiWindowData = false;
        magnifier::uiWindowProc(nullptr, WM_NULL, 0, 0);
        require(magnifier::nativeUi.load() == nullptr,
                "unverified s_WindowProc layout does not dereference GWLP_USERDATA on WM_NULL");
        magnifier::verifiedUiWindowData = true;
        magnifier::uiWindowProc(nullptr, WM_NULL, 0, 0);
        require(magnifier::nativeUi.load() == reinterpret_cast<void*>(0x6789),
                "verified s_WindowProc recovers UI pointer via GWLP_USERDATA");

        prepareCold();
        const auto uiOnly = compatibility::nativePlan(0xFFF & ~compatibility::symbol(4) & ~compatibility::symbol(11));
        state.nativeCaps = uiOnly.capabilities;
        magnifier::useAuthoritativeUiLevel = false;
        magnifier::nativeUi.store(nullptr);
        monitorScale = 1.75;
        magnifier::uiWindowProc(nullptr, WM_NULL, 0, 0);
        require(state.magnifierReady && !magnifier::nativeSelf.load() && state.nativeLevel == 17500 &&
                (state.nativeCaps & compatibility::NativeUiLevel) && !directWrites && !uiCalls,
                "verified UI-only recovery adopts per-monitor zoom without a renderer pointer or changing the view");
        currentMode = 3;
        magnifier::uiWindowProc(nullptr, WM_NULL, 0, 0);
        require(!state.magnifierReady && !directWrites && !uiCalls,
                "UI-only recovery still declines control of lens mode");
        currentMode = 2;

        // 5. validOptionsKeeper fails closed when OptionsKeeper returns out-of-range ABI garbage.
        magnifier::getOption = [](void*, int name) -> long {
            return name == 4 ? 99 : name == 14 ? 100 : 100;
        };
        require(!magnifier::refreshControlReady() && !state.magnifierReady && state.nativeError == ERROR_NOT_SUPPORTED,
                "out-of-range OptionsKeeper ABI fails closed without writing options");

        // 6. recoverRenderer validates OptionsKeeper and adopts per-monitor zoom on hot reload.
        magnifier::nativeSelf.store(nullptr);
        magnifier::recoverRenderer(reinterpret_cast<void*>(0x2000));
        require(magnifier::nativeSelf.load() == nullptr,
                "recoverRenderer refuses out-of-range OptionsKeeper ABI");
        magnifier::getOption = origGetOption;
        prepareCold();
        magnifier::useAuthoritativeUiLevel = false;
        magnifier::ensureUi(reinterpret_cast<void*>(0x1000));
        visibleView = {1.0, 0, 0};
        monitorScale = 1.75;
        magnifier::recoverRenderer(reinterpret_cast<void*>(0x2000));
        require(magnifier::useAuthoritativeUiLevel && state.nativeLevel == 17500 &&
                magnifier::trackingInitialized.load(),
                "recoverRenderer adopts active per-monitor zoom on hot reload");

        // 7. Authoritative UI still publishes and acknowledges sequence N when same actor queues N+1 mid-call,
        //    but yields without overwriting if a different actor changes inputRevision mid-call.
        prepareCold();
        magnifier::useAuthoritativeUiLevel = true;
        state.nativeCaps = compatibility::NativeCore | compatibility::NativeUiLevel;
        static bridge::Record* liveState = nullptr;
        liveState = &state;
        magnifier::setLevel = [](void* self, long value) {
            apply(self, value);
            liveState->requestedSequence = 921; // Same actor queues next frame while setLevel runs.
            liveState->requestedLevel = 14000;
        };
        deliver(13000, 920);
        require(state.nativeLevel == 13000 && state.appliedSequence == 920 && state.requestedSequence == 921,
                "authoritative UI publishes and acks sequence N even when same actor queues N+1 mid-call");
        magnifier::setLevel = [](void* self, long value) {
            apply(self, value);
            InterlockedIncrement(&liveState->inputRevision); // A newer actor takes ownership mid-call.
        };
        deliver(15000, 922);
        require(state.nativeLevel == 13000 && state.appliedSequence == 920,
                "authoritative UI does not overwrite state when another actor advances inputRevision mid-call");
        magnifier::setLevel = apply;

        // 8. heartbeatFresh tolerates +1 ms cross-core clock skew without unsigned underflow.
        bridge::Record hb{};
        hb.heartbeat = 1001;
        require(bridge::heartbeatAge(hb, 1000) == 0 && bridge::heartbeatAge(hb, 1251) == 250,
                "status reports a bounded heartbeat age when the host updates during sampling");
        require(bridge::heartbeatFresh(hb, 1000) && !bridge::heartbeatFresh(hb, 1252),
                "heartbeatFresh tolerates +1 ms future skew and expires after 250 ms");
        hb.heartbeat = 0;
        require(!bridge::heartbeatAge(hb, 1000) && !bridge::heartbeatFresh(hb, 1000),
                "a missing heartbeat has no age and cannot mark the host ready");

        magnifier::getOption = origGetOption;
        magnifier::readTransform = origReadTransform;
        magnifier::readMonitorTransform = origReadMonitor;
        magnifier::originalSavePerMonitor = origSavePerMonitor;
        magnifier::useAuthoritativeUiLevel = false;
    }
    {
        magnifier::mapping.useTestRecord(&state);
        state.controlEnabled = 1; state.windowsControlsOnly = 0; state.nativeLevel = 20000;
        state.down = 0; state.phase = 0; state.heartbeat = GetTickCount64();
        state.typingWindow = 321; state.typingAt = state.heartbeat;
        magnifier::stopping.store(false); magnifier::protectTypingPointer.store(true);
        magnifier::applyingPinch = false; magnifier::nativeCommandDepth = 0;
        magnifier::originalMoveMouse = cursorWarp; magnifier::originalClipCursor = clipBackend;
        magnifier::typingGuiInfo = [](DWORD, GUITHREADINFO* info) -> BOOL {
            info->hwndFocus = reinterpret_cast<HWND>(321); return TRUE;
        };
        magnifier::typingPointer = [](POINT* point) -> BOOL { *point = {50,50}; return TRUE; };
        const int before = cursorWarps, beforeLimits = clipLimits, beforeRelease = clipReleases;
        const RECT excludes{0,0,20,20}, includes{0,0,100,100};
        magnifier::moveMouse(nullptr, {10,10});
        magnifier::clipCursor(&excludes); magnifier::clipCursor(&includes);
        require(cursorWarps == before && clipReleases == beforeRelease+1 && clipLimits == beforeLimits+1,
                "typing protects a stationary pointer from synthetic warps and clipping that would displace it");
        state.typingWindow = 654; magnifier::moveMouse(nullptr, {10,10});
        require(cursorWarps == before+1, "focus changing to another control immediately releases the pointer");
        state.typingWindow = 321; state.typingAt -= 751; magnifier::moveMouse(nullptr, {10,10});
        require(cursorWarps == before+2, "a completed typing burst expires without a timer");
        state.typingAt = GetTickCount64(); state.windowsControlsOnly = 1; magnifier::moveMouse(nullptr, {10,10});
        require(cursorWarps == before+3, "Windows-only mode passes an outstanding typing warp through");
        state.windowsControlsOnly = 0; magnifier::protectTypingPointer.store(false); magnifier::moveMouse(nullptr, {10,10});
        require(cursorWarps == before+4, "the Windhawk typing preference restores Windows pointer behavior");
    }
    std::cout << checks << " native adapter checks passed; fake backend; desktop unchanged\n";
}
