// Exercise the real Win32/HID helpers without starting the host or changing zoom.
#define PINCH_ZOOM_STANDALONE
#define PINCH_ZOOM_RUNTIME_TEST
#define wmain diagnostic_main
#include "../mods/kde-pinch-zoom.wh.cpp"
#undef wmain
#include <iostream>

namespace {
pinch::View simulated;
POINT cursor{200, 150};
BOOL WINAPI readView(float* level, int* x, int* y) {
    *level = static_cast<float>(simulated.zoom); *x = simulated.x; *y = simulated.y; return TRUE;
}
unsigned transformWrites = 0;
BOOL WINAPI writeView(float level, int x, int y) { ++transformWrites; simulated = {level, x, y}; return TRUE; }
BOOL WINAPI readCursor(POINT* point) { *point = cursor; return TRUE; }
BOOL WINAPI failReadCursor(POINT*) { return FALSE; }
bool queryFails = false;
LONG queryFlags = WTS_SESSIONSTATE_UNLOCK;
BOOL WINAPI querySession(HANDLE, DWORD, WTS_INFO_CLASS, LPWSTR* data, DWORD* bytes) {
    static WTSINFOEXW information{}; information.Level = 1;
    information.Data.WTSInfoExLevel1.SessionState = WTSActive;
    information.Data.WTSInfoExLevel1.SessionFlags = queryFlags;
    if (queryFails) return FALSE;
    *data = reinterpret_cast<LPWSTR>(&information); *bytes = sizeof(information); return TRUE;
}
void WINAPI freeSession(PVOID) {}

std::vector<UINT> menuRegistrations;
int freeShortcut = 1;
BOOL WINAPI registerMenuKey(HWND, int id, UINT modifiers, UINT vk) {
    if (id != runtime::kMenuHotkey || vk != 'M') return FALSE;
    menuRegistrations.push_back(modifiers);
    return static_cast<int>(menuRegistrations.size()) == freeShortcut;
}
pinch::Config savedMenu;
bool saveTestMenu(quick_menu::Command command) {
    if (command == quick_menu::Command::ToggleWindowsControls) {
        savedMenu.keyboardInterop = !savedMenu.keyboardInterop;
        return true;
    }
    if (command == quick_menu::Command::ToggleReading) {
        savedMenu.disableReading = !savedMenu.disableReading;
        return true;
    }
    if (command != quick_menu::Command::BorderBlue) return false;
    savedMenu.menuBorder = 2;
    return true;
}

std::vector<std::uintptr_t> windowList{1, 2, 3};
HWND foreground = reinterpret_cast<HWND>(1), requestedWindow = nullptr;
unsigned windowRequests = 0;
enum class ActivationMode { Immediate, Deferred, Reject };
ActivationMode activationMode = ActivationMode::Immediate;
BOOL WINAPI enumerateWindows(WNDENUMPROC, LPARAM parameter) {
    *reinterpret_cast<std::vector<std::uintptr_t>*>(parameter) = windowList; return TRUE;
}
HWND WINAPI foregroundWindow() { return foreground; }
HWND WINAPI rootWindow(HWND window, UINT) { return window; }
BOOL WINAPI validWindow(HWND window) {
    return std::find(windowList.begin(), windowList.end(), reinterpret_cast<std::uintptr_t>(window)) != windowList.end();
}
BOOL WINAPI iconicWindow(HWND) { return FALSE; }
BOOL WINAPI showWindow(HWND, int) { return TRUE; }
BOOL WINAPI activateWindow(HWND window) {
    ++windowRequests; requestedWindow = window;
    if (activationMode == ActivationMode::Reject) return FALSE;
    if (activationMode == ActivationMode::Immediate) foreground = window;
    return TRUE;
}
void resetWindows(ActivationMode mode = ActivationMode::Immediate) {
    windowList = {1, 2, 3}; foreground = reinterpret_cast<HWND>(1);
    requestedWindow = nullptr; windowRequests = 0; activationMode = mode;
}

}

namespace runtime {
struct WindowSwitcherTestAccess {
    static void fake() {
        WindowSwitcher::apiEnumerate = enumerateWindows; WindowSwitcher::apiForeground = foregroundWindow;
        WindowSwitcher::apiActivate = ::activateWindow; WindowSwitcher::apiAncestor = rootWindow;
        WindowSwitcher::apiValid = validWindow; WindowSwitcher::apiIconic = iconicWindow; WindowSwitcher::apiShow = showWindow;
    }
};
struct HostTestAccess {
    static bool menuZoomAvailable(Host& host) { return host.menuZoomAvailable(); }
    static int menuShortcut() { return Host::registerMenuShortcut(nullptr, registerMenuKey); }
    static void menu(Host& host, quick_menu::Command command, ULONGLONG now) { host.chooseMenu(command, now); }
    static int border(Host& host) { return host.config_.menuBorder; }
    static void menuSettings(Host& host) {
        savedMenu = host.config_;
        host.readSettings_ = []() { return savedMenu; };
        host.writeMenu_ = saveTestMenu;
    }
    static void prepare(Host& host, bridge::Record& record) {
        host.bridge_.useTestRecord(&record);
        host.activity_.snapshot(true, true); host.sessionActive_ = true;
        host.wtsRegistered_ = true; host.sessionSnapshot_ = true;
        host.querySession_ = querySession; host.freeSession_ = freeSession;
        host.zoom_.useTestBackend(readView, writeView, readCursor);
    }
    static void nativeBackend(Host& host, bridge::Record& record) {
        host.zoom_.useTestBackend(readView, writeView, readCursor, true);
        host.zoom_.useTestNativeRecord(&record);
    }
    static void rejectZoomTarget(Host& host) {
        host.zoom_.useTestBackend(readView, writeView, failReadCursor);
    }
    static void input(Host& host, int delta, LONG epoch, ULONGLONG now) { host.wheelInput(delta, epoch, now, now); }
    static void tick(Host& host, ULONGLONG now) { host.render(now); }
    static void toggleZoom(Host& host, ULONGLONG now) { host.toggleZoomMode(now); }
    static void resetMouse(Host& host) { host.resetFromMouse(); }
    static void windows(Host& host, WindowSwitcher& backend) { host.windowSwitcher_ = &backend; }
    static int windowPending(Host& host, ULONGLONG now) { return host.windowWheel_.pending(now); }
    static void cancel(Host& host) { host.cancelWheel(); }
    static bool active(Host& host) { return host.wheel_.active(); }
    static double goal(Host& host) { return host.wheel_.goal(); }
    static void resume(Host& host, ULONGLONG now) { host.activity_.resume(); host.applySessionState(); host.refreshSession(now, true); }
    static void refresh(Host& host, ULONGLONG now) { host.refreshSession(now); }
    static bool sessionActive(Host& host) { return host.sessionActive_; }
    static void frame(Host& host, HANDLE id, const std::vector<pinch::Contact>& contacts, ULONGLONG now) {
        auto& device = host.devices_[id]; device.valid = true;
        host.frame(id, device, contacts, now, 16);
    }
    static bool seedPending(Host& host, HANDLE id) { return host.devices_[id].coldPinchSeed.has_value(); }
    static void deliverSeed(Host& host, ULONGLONG now) { host.applyColdPinch(now); }
    static void activeDevice(Host& host, HANDLE id) { host.activeDevice_ = id; }
    static void restart(Host& host) { host.restartGestureTracking(); }
    static void configure(Host& host) { host.bridge_.configure(host.interactiveConfig()); }
    static void lock(Host& host) { host.activity_.lock(); host.applySessionState(); }
    static void unlock(Host& host) { host.activity_.unlock(); host.applySessionState(); }
};
}
namespace {
// One fake host fixture keeps UI readiness, protocol flags and a live process
// coherent. Every transform remains in simulated; no host window is created.
struct HostFixture {
    bridge::Record record{};
    runtime::Host host{pinch::Config{}};
    explicit HostFixture(LONG revision, pinch::View initial = {2, 0, 0}, const pinch::Config& config = {})
        : host(config) {
        simulated = initial; cursor = {200, 150};
        record.magnifierPid = static_cast<LONG>(GetCurrentProcessId());
        record.magnifierReady = 1;
        record.nativeCaps = compatibility::NativeCore | compatibility::NativeWheel;
        record.enabled = 1; record.controlEnabled = 1; record.inputRevision = revision;
        record.nativeLevel = static_cast<LONG>(std::lround(initial.zoom * 10000));
        runtime::HostTestAccess::prepare(host, record);
    }
};
}
namespace {
const HANDLE pinchDevice = reinterpret_cast<HANDLE>(0x11);
std::vector<pinch::Contact> pinchContacts(double scale) {
    return {{1, {50 - 15 * scale, 30}}, {2, {50, 30}}, {3, {50 + 15 * scale, 30}}};
}
void prepareColdPinch(HostFixture& fixture) {
    fixture.record.magnifierReady = 0;
    fixture.record.gateReady = 1; fixture.record.shellPid = static_cast<LONG>(GetCurrentProcessId());
    runtime::HostTestAccess::nativeBackend(fixture.host, fixture.record);
}
void beginColdPinch(HostFixture& fixture) {
    runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(1), 1000);
    runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(1.1), 1016);
}
}
int wmain(int argc, wchar_t** argv) {
    int checks = 0;
    const auto require = [&](bool valid, const char* name) {
        if (!valid) {
            std::cerr << "FAIL " << name << '\n';
            std::exit(1);
        }
        ++checks;
    };
    {
        using quick_menu::Command;
        const auto id = [](Command command) { return static_cast<UINT>(command); };
        constexpr UINT primary = MOD_WIN | MOD_ALT | MOD_NOREPEAT;
        for (int candidate = 1; candidate <= 3; ++candidate) {
            menuRegistrations.clear(); freeShortcut = candidate;
            require(runtime::HostTestAccess::menuShortcut() == candidate &&
                    menuRegistrations == (candidate == 1 ? std::vector<UINT>{primary} : std::vector<UINT>{primary, primary | MOD_CONTROL}),
                    "menu only registers the two no-repeat Win+M chords and detects conflicts");
        }
        pinch::Config config;
        config.menuBorder = 2; config.keyboardStep = 25; config.touchpadControls = false; config.disableReading = false;
        for (bool spanish : {false, true}) {
            HMENU menu = runtime::QuickMenu::build(config, spanish, true, false, true, 2);
            require(menu && IsMenu(menu), "the menu builds as a native HMENU on demand");
            wchar_t zoomLabel[64]{};
            GetMenuStringW(menu, id(Command::ZoomIn), zoomLabel, ARRAYSIZE(zoomLabel), MF_BYCOMMAND);
            require(std::wstring(zoomLabel) == (spanish ? L"&Acercar" : L"Zoom &in"),
                    "accessible menu strings use the selected Windows UI language");
            require(!(GetMenuState(menu, id(Command::ZoomIn), MF_BYCOMMAND) & MF_GRAYED) &&
                     (GetMenuState(menu, id(Command::ZoomOut), MF_BYCOMMAND) & MF_GRAYED),
                    "a closed Magnifier exposes startup zoom and disables operations requiring a live native view");
            require((GetMenuState(menu, id(Command::ToggleReading), MF_BYCOMMAND) & MF_CHECKED) &&
                    !(GetMenuState(menu, id(Command::ToggleTouchpad), MF_BYCOMMAND) & MF_CHECKED),
                    "checkboxes expose permitted reading and touchpad preferences");
            require((GetMenuState(GetSubMenu(menu, 7), id(Command::BorderBlue), MF_BYCOMMAND) & MF_CHECKED) &&
                    (GetMenuState(GetSubMenu(menu, 8), id(Command::Keyboard25), MF_BYCOMMAND) & MF_CHECKED),
                    "native radio groups show the effective border and keyboard increment");
            DestroyMenu(menu);
            auto blocked = config;
            blocked.disableReading = true;
            menu = runtime::QuickMenu::build(blocked, spanish, true, true, true, 2, false);
            const UINT readFlags = GetMenuState(menu, id(Command::ToggleReading), MF_BYCOMMAND);
            wchar_t readingLabel[96]{};
            GetMenuStringW(menu, id(Command::ToggleReading), readingLabel, ARRAYSIZE(readingLabel), MF_BYCOMMAND);
            require(readFlags != UINT(-1) && (readFlags & MF_GRAYED) && (readFlags & MF_CHECKED) &&
                    std::wstring(readingLabel).find(L"Windows") != std::wstring::npos,
                    "an unsupported live reader is labelled as Windows-controlled and cannot be toggled");
            DestroyMenu(menu);
            bridge::Record state{};
            state.nativeCaps = compatibility::NativeCore | compatibility::NativePointerGuard;
            state.gateCaps = compatibility::GateVisibility;
            const auto support = runtime::activeSupport(&state, true, true);
            require(!support.threeFingerGate && support.pinchPointerGuard,
                    "shell visibility alone cannot advertise pinch filtering");
            menu = runtime::QuickMenu::build(config, spanish, true, true, true, 2, true, support);
            HMENU status = GetSubMenu(menu, 11);
            wchar_t row[96]{};
            GetMenuStringW(status, 1, row, ARRAYSIZE(row), MF_BYPOSITION);
            require(GetMenuItemCount(status) == 4 && std::wstring(row).find(L"Windows") != std::wstring::npos,
                    "compatibility menu exposes the Windows gesture fallback");
            DestroyMenu(menu);
            auto nativeMode = config;
            nativeMode.keyboardInterop = false;
            menu = runtime::QuickMenu::build(nativeMode, spanish, false, true, true, 2, false, support);
            const UINT modeState = GetMenuState(GetSubMenu(menu, 11), id(Command::ToggleWindowsControls), MF_BYCOMMAND);
            wchar_t trackingLabel[96]{};
            GetMenuStringW(GetSubMenu(menu, 11), 2, trackingLabel, ARRAYSIZE(trackingLabel), MF_BYPOSITION);
            require(modeState != UINT(-1) && (modeState & MF_CHECKED) && !(modeState & MF_GRAYED) &&
                    (GetMenuState(menu, id(Command::ToggleTouchpad), MF_BYCOMMAND) & MF_GRAYED) &&
                    std::wstring(trackingLabel).find(L"Windows") != std::wstring::npos,
                    "the Windows-only menu can always be switched off and shows inactive custom controls");
            DestroyMenu(menu);
            state.gateCaps = compatibility::GateSwipe;
            const auto stopped = runtime::activeSupport(&state, false, false);
            require(!stopped.threeFingerGate && !stopped.pinchPointerGuard &&
                    runtime::activeSupport(&state, true, false).threeFingerGate,
                    "a stopped owner cannot advertise stale capabilities");
        }
    }
    {
        using quick_menu::Command;
        HostFixture fixture(1);
        auto& host = fixture.host; auto& state = fixture.record;
        runtime::HostTestAccess::nativeBackend(host, state);
        runtime::HostTestAccess::menu(host, Command::ZoomIn, 1000);
        require(state.pendingCommand == 1 && !state.requestedSequence, "zoom-in selects the native Magnifier increment");
        runtime::HostTestAccess::menu(host, Command::ZoomOut, 1001);
        require(state.pendingCommand == 2, "zoom-out selects the native Magnifier decrement");
        runtime::HostTestAccess::menu(host, Command::ZoomReset, 1002);
        require(state.pendingCommand == 3, "menu reset routes through the native 100 percent command");
        state.pendingCommand = 0; state.nativeViewMode = 3;
        runtime::HostTestAccess::menu(host, Command::ZoomIn, 1003);
        state.nativeViewMode = 1;
        runtime::HostTestAccess::menu(host, Command::ZoomOut, 1004);
        require(!state.pendingCommand, "lens and docked modes keep their native controls");
        state.magnifierPid = 0; state.magnifierReady = 0;
        require(runtime::HostTestAccess::menuZoomAvailable(host),
                "docked mode left by a closed Magnifier cannot disable the next startup");
        state.nativeViewMode = 3;
        require(runtime::HostTestAccess::menuZoomAvailable(host),
                "lens mode left by a closed Magnifier cannot disable the next startup");
    }
    {
        using quick_menu::Command;
        HostFixture fixture(2);
        auto& host = fixture.host; auto& state = fixture.record;
        runtime::HostTestAccess::menuSettings(host);
        runtime::HostTestAccess::input(host, 120, state.inputRevision, 1000);
        const LONG epoch = state.inputRevision;
        runtime::HostTestAccess::menu(host, Command::BorderBlue, 1001);
        require(runtime::HostTestAccess::border(host) == 2 && state.inputRevision == epoch &&
                runtime::HostTestAccess::active(host), "applying a border preference preserves input ownership and wheel motion");
        state.readingReady = 0;
        runtime::HostTestAccess::menu(host, Command::ToggleReading, 1002);
        require(savedMenu.disableReading, "a reader losing support while the menu is open cannot change the saved preference");
        state.readingReady = 1;
        runtime::HostTestAccess::menu(host, Command::ToggleReading, 1003);
        require(!savedMenu.disableReading, "a supported live reader accepts its menu preference");
        state.magnifierPid = 0; state.magnifierReady = 0; state.readingReady = 0;
        runtime::HostTestAccess::menu(host, Command::ToggleReading, 1004);
        require(savedMenu.disableReading, "the reader preference can be selected before the next Magnifier session");
    }
    {
        using quick_menu::Command;
        HostFixture fixture(3);
        auto& host = fixture.host; auto& state = fixture.record;
        state.magnifierReady = 0;
        runtime::HostTestAccess::menu(host, Command::ZoomIn, 1000);
        state.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 1016);
        require(state.pendingCommand == 1, "cold zoom-in delivers one native increment when Magnifier becomes ready");
        state.pendingCommand = 0;
        runtime::HostTestAccess::tick(host, 1032);
        require(!state.pendingCommand, "startup cannot replay the menu increment");
        state.magnifierReady = 0;
        runtime::HostTestAccess::menu(host, Command::ZoomIn, 1100);
        runtime::HostTestAccess::lock(host);
        runtime::HostTestAccess::unlock(host);
        state.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 1116);
        require(!state.pendingCommand, "session lock cancels startup zoom before the new native view arrives");
        state.magnifierReady = 0;
        runtime::HostTestAccess::menu(host, Command::ZoomIn, 1200);
        state.nativeViewMode = 3; state.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 1216);
        state.nativeViewMode = 2;
        runtime::HostTestAccess::tick(host, 1232);
        require(!state.pendingCommand, "a new owner in lens mode cancels startup without replay on returning to fullscreen");
    }
    {
        HostFixture fixture(1);
        auto& host = fixture.host; auto& record = fixture.record;
        record.gateReady = 1; record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1008);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.2), 1016);
        const LONG sequence = record.requestedSequence;
        require(sequence > 0, "intentional pinch publishes the starting target");
        for (unsigned frame = 1; frame <= 480; ++frame) {
            auto contacts = pinchContacts(1.2 + 0.004 * std::sin(frame * 1.57));
            for (auto& contact : contacts) {
                contact.point.x += frame / 40.0;
                contact.point.y -= frame / 80.0;
            }
            runtime::HostTestAccess::frame(host, pinchDevice, contacts, 1016 + frame * 8);
        }
        require(record.down && record.pinchFrameTime == 4856 && record.phase == static_cast<LONG>(pinch::Phase::Pinch) &&
                record.requestedSequence == sequence, "translated contacts refresh pointer protection without new zoom targets");
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 4864);
        require(!record.down && !record.pinchFrameTime, "lifting releases the stationary pinch guard");
    }
    {
        pinch::Config config; config.keyboardStep = 50;
        HostFixture fixture(1, {2.35, 40, 30}, config);
        auto& host = fixture.host; auto& state = fixture.record;
        runtime::HostTestAccess::nativeBackend(host, state);
        runtime::HostTestAccess::menuSettings(host);
        runtime::HostTestAccess::input(host, 120, state.inputRevision, 1000);
        state.pendingCommand = 3; state.requestedSequence = 9; state.startAtNormal = 1;
        state.typingAt = 1001; state.typingWindow = 1234;
        runtime::HostTestAccess::menu(host, quick_menu::Command::ToggleWindowsControls, 1002);
        require(state.windowsControlsOnly && !state.controlEnabled && !state.wheelEnabled && !state.enabled &&
                !state.keyboardStep && !state.pendingCommand && state.appliedSequence == 9 && !state.startAtNormal &&
                !runtime::HostTestAccess::active(host) && !state.typingAt && !state.typingWindow && state.nativeLevel == 23500,
                "Windows-only handoff cancels stale actions, releases mouse/touchpad and leaves 235 percent intact");
        state.nativeLevel = 27000; // Windows owns the level while managed controls are off.
        runtime::HostTestAccess::menu(host, quick_menu::Command::ToggleWindowsControls, 1004);
        require(!state.windowsControlsOnly && state.controlEnabled && state.wheelEnabled && state.enabled &&
                state.keyboardStep == 50 && !state.pendingCommand && state.nativeLevel == 27000,
                "the same menu restores custom input and its saved step without resetting zoom");
    }
    {
        pinch::Config config; config.touchpadControls = false;
        HostFixture fixture(1, {1, 0, 0}, config);
        runtime::HostTestAccess::nativeBackend(fixture.host, fixture.record);
        runtime::HostTestAccess::configure(fixture.host);
        fixture.record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        fixture.record.gateReady = 1;
        runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(1.1), 1016);
        require(!fixture.record.down && !fixture.record.enabled && !fixture.record.instantSwitch &&
                    !fixture.record.requestedSequence && fixture.host.statistics().pinches == 0,
                "touchpad opt-out leaves three-finger gestures to Windows");
        runtime::HostTestAccess::input(fixture.host, 120, fixture.record.inputRevision, 1020);
        require(fixture.record.wheelEnabled && runtime::HostTestAccess::active(fixture.host),
                "the wheel can drive core zoom with touchpad controls off");
    }
    {
        pinch::Config config; config.mouseControls = false;
        HostFixture fixture(1, {1, 0, 0}, config);
        runtime::HostTestAccess::nativeBackend(fixture.host, fixture.record);
        runtime::HostTestAccess::configure(fixture.host);
        runtime::HostTestAccess::toggleZoom(fixture.host, 1000);
        runtime::HostTestAccess::input(fixture.host, 120, fixture.record.inputRevision, 1000);
        require(fixture.record.controlEnabled && fixture.record.instantSwitch &&
                    !fixture.record.wheelEnabled && fixture.record.disableReading &&
                    !fixture.record.zoomModeActive && !runtime::HostTestAccess::active(fixture.host),
                "mouse opt-out preserves touchpad, core and independently configured native reading suppression");
        require(fixture.record.menuBorder == config.menuBorder + 1, "host publishes the configured border for Magnifier");
        fixture.record.nativeLevel = 14000;
        runtime::HostTestAccess::tick(fixture.host, 1016);
        require(fixture.record.zoomModeActive && fixture.record.nativeLevel == 14000,
                "the border state can mark magnification with mouse controls off");
    }
    {
        HostFixture fixture(1, {1, 0, 0});
        auto& record = fixture.record;
        auto& host = fixture.host;
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::toggleZoom(host, 100);
        require(record.zoomModeActive && record.nativeLevel == 10000 &&
                !record.requestedSequence && !record.pendingCommand,
                "the chord arms controls at 100 percent without adding zoom");
        record.nativeLevel = 17500;
        runtime::HostTestAccess::tick(host, 116);
        runtime::HostTestAccess::toggleZoom(host, 132);
        require(!record.zoomModeActive && record.nativeLevel == 17500 &&
                !record.requestedSequence && !record.pendingCommand,
                "the chord disarms controls without changing zoom");
        runtime::HostTestAccess::tick(host, 148);
        require(!record.zoomModeActive, "an old magnified level cannot undo deliberate disarm");
        record.nativeLevel = 22500;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Keyboard);
        InterlockedIncrement(&record.nativeCommands);
        runtime::HostTestAccess::tick(host, 164);
        require(record.zoomModeActive && record.nativeLevel == 22500 &&
                !record.requestedSequence && !record.pendingCommand,
                "a genuinely new keyboard zoom result re-arms at its actual factor");
        runtime::HostTestAccess::resetMouse(host);
        require(!record.zoomModeActive && record.pendingCommand == 3,
                "an armed middle click disarms and requests a reset");
        runtime::HostTestAccess::tick(host, 180);
        require(!record.zoomModeActive, "the previously magnified factor cannot arm during a reset");
        record.pendingCommand = 0; record.nativeLevel = 10000;
        runtime::HostTestAccess::tick(host, 196);
        require(!record.zoomModeActive, "the acknowledged normal factor remains disarmed");
    }
    {
        HostFixture fixture(10);
        auto& record = fixture.record;
        auto& host = fixture.host;
        runtime::HostTestAccess::tick(host, 100);
        require(record.zoomModeActive, "the effective mouse mode is active above normal zoom");
        record.overviewSavedLevel = 20000; record.nativeLevel = 10000;
        runtime::HostTestAccess::tick(host, 116);
        require(record.zoomModeActive, "temporary Task View normalization retains the saved magnified mode");
        record.magnifierReady = 0;
        runtime::HostTestAccess::tick(host, 132);
        require(!record.zoomModeActive, "loss of native availability stops public mouse-only mode");
        record.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 148);
        require(record.zoomModeActive, "transient backend readiness does not erase the saved magnified mode");
        runtime::HostTestAccess::lock(host);
        require(!record.zoomModeActive, "the session lock clears public zoom mode immediately");
    }
    {
        const auto mutexName = L"Local\\BetterMagnifier.TestLease." + std::to_wstring(GetCurrentProcessId());
        runtime::SessionLease owner, duplicate;
        require(owner.acquire(mutexName.c_str()), "first shell candidate reserves the session role");
        require(!duplicate.acquire(mutexName.c_str()), "a second candidate cannot replace the published shell");
        owner.release();
        require(duplicate.acquire(mutexName.c_str()), "session role becomes available after the owner unloads");
    }
    {
        HostFixture fixture(20, {2, 0, 0});
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.gateReady = 1;
        record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        runtime::HostTestAccess::nativeBackend(host, record);
        bridge::enqueueWheel(&record, 120, 20, 1080);
        runtime::HostTestAccess::tick(host, 1088);
        require(record.requestedSequence && record.requestSource == static_cast<LONG>(bridge::InputSource::Wheel),
                "a real submitted wheel objective exists before the pinch begins");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1100);
        record.currentSource = static_cast<LONG>(bridge::InputSource::Wheel);
        record.nativeLevel = 23500;
        simulated.zoom = 2.1;
        bridge::enqueueWheel(&record, 180, 20, 1101);
        const LONG wheelSequence = record.requestedSequence;
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.12), 1116);
        require(record.requestedSequence == wheelSequence + 1 && record.requestInputRevision != 20 &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch) &&
                record.requestedLevel == 23500 && !record.wheelPacket && !record.wheelActive,
                "an outward pinch cancels queued wheel input without reverting from acknowledged 235% to a lagging 210% sample");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.14), 1120);
        const LONG firstOutward = record.requestedLevel;
        require(firstOutward > 23500, "the next outward pinch frame increases from its non-reversing handoff");
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1121);
        runtime::HostTestAccess::tick(host, 1122);
        const LONG wheelDuringPinch = record.requestedLevel;
        require(std::abs(wheelDuringPinch - firstOutward * (1 + pinch::Config{}.wheelStep / 100.0)) <= 1 &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::PinchWheel) && !record.wheelActive,
                "wheel travel changes the recognizer's shared factor instead of starting a competing animation");
        record.nativeLevel = 28000;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Keyboard);
        record.appliedSequence = record.requestedSequence;
        InterlockedIncrement(&record.nativeCommands); InterlockedIncrement(&record.zoomRevision); InterlockedIncrement(&record.inputRevision);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.18), 1132);
        const LONG beforeLift = record.requestedLevel;
        require(beforeLift > 28000 && beforeLift < 32000 && record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch),
                "following finger travel adopts a newer native keyboard zoom without snapping to a prior source");
        bridge::enqueueWheel(&record, 30, record.inputRevision, 1147);
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 1148);
        const LONG lastPinch = record.requestedLevel;
        require(!record.down && record.zoomModeActive && lastPinch > beforeLift &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::PinchWheel),
                "wheel travel before lift is included in the last pinch target; the mode stays above 100%");
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1150);
        runtime::HostTestAccess::tick(host, 1164);
        const double expected = lastPinch / 10000.0 * (1 + pinch::Config{}.wheelStep / 100.0);
        require(record.requestSource == static_cast<LONG>(bridge::InputSource::Wheel) &&
                std::abs(runtime::HostTestAccess::goal(host) - expected) < 0.0001,
                "a wheel event after lift continues from the final unacknowledged pinch target");
    }
    {
        HostFixture fixture(22, {1, 0, 0}); // The classic sensor is at 100% during per-monitor zoom.
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.gateReady = 1;
        record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        record.nativeCaps = compatibility::NativeCore | compatibility::NativeUiLevel;
        record.nativeLevel = 23500;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Wheel);
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1100);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(0.88), 1116);
        require(record.requestedSequence == 1 && record.requestedLevel == 23500 &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch),
                "inward pinch takes over the per-monitor wheel level when the classic sensor stays at 100 percent");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(0.85), 1120);
        require(record.requestedSequence == 2 && record.requestedLevel > 10000 && record.requestedLevel < 23500,
                "the next inward frame gradually reduces the inherited per-monitor zoom");
    }
    {
        HostFixture fixture(21, {2, 0, 0});
        auto& record = fixture.record;
        auto& host = fixture.host;
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::tick(host, 1080);
        bridge::enqueueWheel(&record, -12000, 21, 1081);
        runtime::HostTestAccess::tick(host, 1088);
        runtime::HostTestAccess::tick(host, 1120);
        require(record.requestedLevel == 10000 && record.zoomModeActive,
                "the main wheel requests exactly normal zoom without losing armed mode");
        record.nativeLevel = 10000;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Pinch);
        runtime::HostTestAccess::tick(host, 1136);
        require(record.zoomModeActive, "a native floor still waiting for its wheel acknowledgement cannot disarm from the old source");
        record.appliedSequence = record.requestedSequence;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Wheel);
        runtime::HostTestAccess::tick(host, 1152);
        require(record.zoomModeActive, "an acknowledged main-wheel floor latches the zoom mode at 100 percent");
        bridge::enqueueWheel(&record, 30, record.inputRevision, 1154);
        runtime::HostTestAccess::tick(host, 1160);
        require(record.zoomModeActive && record.requestedLevel > 10000,
                "the first reverse wheel frame zooms again without a rearm chord");
        runtime::HostTestAccess::resetMouse(host);
        require(!record.zoomModeActive && record.pendingCommand == 3,
                "central reset clears the wheel's floor latch and prevents stale acknowledgement from restoring it");
    }
    {
        HostFixture fixture(22, {1.2, 0, 0});
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.gateReady = 1;
        record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1180);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1196);
        bridge::enqueueWheel(&record, -12000, record.inputRevision, 1200);
        runtime::HostTestAccess::tick(host, 1204);
        const LONG floorSequence = record.requestedSequence;
        require(record.requestedLevel == 10000 && record.requestSource == static_cast<LONG>(bridge::InputSource::PinchWheel),
                "wheel input merged into a live pinch still identifies itself as the actor that reached the floor");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1212);
        require(record.requestedSequence == floorSequence,
                "a stationary pinch cannot relabel the wheel's unacknowledged floor");
        record.nativeLevel = 10000;
        record.currentSource = record.requestSource;
        record.appliedSequence = floorSequence;
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 1228);
        require(!record.down && record.zoomModeActive, "the mixed wheel floor remains armed after releasing the touchpad");
    }
    {
        HostFixture fixture(45, {1, 0, 0});
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.gateReady = 1; record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1180);
        require(!record.zoomModeActive, "unclassified contacts do not activate the zoom mode");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1196);
        require(record.zoomModeActive, "a recognized pinch activates zoom controls at normal factor");
        record.nativeLevel = 12500;
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 1212);
        require(record.zoomModeActive, "lifting fingers keeps the mode while the actual zoom is magnified");
        record.nativeLevel = 10000;
        record.appliedSequence = record.requestedSequence;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Pinch);
        runtime::HostTestAccess::tick(host, 1228);
        require(!record.zoomModeActive, "returning to normal by pinching disarms without a chord");
    }
    {
        HostFixture fixture(46);
        auto& record = fixture.record;
        runtime::HostTestAccess::tick(fixture.host, 1244);
        record.nativeLevel = 10000;
        record.currentSource = static_cast<LONG>(bridge::InputSource::Keyboard);
        runtime::HostTestAccess::tick(fixture.host, 1260);
        require(!record.zoomModeActive, "the native keyboard still disarms when it returns to normal");
    }
    {
        HostFixture fixture(12);
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.gateReady = 1;
        record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.15), 1016);
        require(record.down && record.pinchFrameTime == 1016, "confirmed pinch identifies its last real HID report");
        runtime::HostTestAccess::tick(host, 1166);
        require(record.down, "polling keeps a fresh pinch active at the contact deadline");
        runtime::HostTestAccess::tick(host, 1167);
        require(!record.down && !record.pinchFrameTime,
                "missing finger lift releases the pinch and pointer protection even while the host is live");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1200);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.15), 1216);
        require(record.down && record.pinchFrameTime == 1216,
                "a new physical pinch works after the abandoned gesture expires");
    }
    {
        HostFixture fixture(13);
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.gateReady = 1;
        record.shellPid = static_cast<LONG>(GetCurrentProcessId());
        runtime::HostTestAccess::nativeBackend(host, record);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.15), 1016);
        require(record.down && record.pinchFrameTime == 1016,
                "the active reader owns the touchpad before the backend rejects an update");
        runtime::HostTestAccess::rejectZoomTarget(host);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.2), 1032);
        require(!record.down && !record.pinchFrameTime && record.phase == static_cast<LONG>(pinch::Phase::Pinch),
                "a failed zoom update immediately releases mouse protection while keeping the pinch's shell completion classification");
    }
    HIDP_VALUE_CAPS caps{};
    caps.LogicalMin = -32768;
    caps.LogicalMax = 32767;
    caps.BitSize = 16;
    require(std::abs(runtime::coordinate(0x8000, caps, 100)) < 0.00001, "signed HID coordinate minimum");
    require(std::abs(runtime::coordinate(0x7FFF, caps, 100) - 100) < 0.00001, "signed HID coordinate maximum");
    caps.LogicalMin = 0;
    caps.LogicalMax = -1;
    caps.BitSize = 32;
    require(runtime::logicalMaximum(caps) == 4294967295.0, "unsigned 32-bit HID maximum");
    caps.PhysicalMin = 0;
    caps.PhysicalMax = 1200;
    caps.Units = 0x11;
    caps.UnitsExp = 0x0E;  // -2, centimetres
    require(std::abs(runtime::physicalMillimeters(caps) - 120) < 0.00001, "HID physical units to millimetres");
    caps.Units = 0;
    require(runtime::physicalMillimeters(caps) == 0, "unknown physical units use fallback");
    caps.Units = 0x13;
    caps.UnitsExp = 0x0F;
    caps.PhysicalMax = 40;
    require(std::abs(runtime::physicalMillimeters(caps) - 101.6) < 0.00001, "English linear HID units");
    {
        runtime::Zoom zoom;
        simulated = {2, 0, 0};
        zoom.useTestBackend(readView, writeView, readCursor);
        require(zoom.target(2.2, true) && zoom.tick(16, 0), "adopt a keyboard zoom before a pinch");
        require(std::abs(simulated.zoom - 2.2) < 0.001, "pinch works above an externally selected zoom");
        const auto before = zoom.revision();
        simulated = {3, 20, 10};
        require(zoom.tick(16, 0) && zoom.revision() != before, "keyboard change rebases rather than locking the controller");
        require(zoom.tick(16, 0) && simulated.x == 20 && simulated.y == 10,
                "external viewport is not overwritten by a stale anchor on the next tick");
        require(zoom.target(2.8, true) && zoom.tick(16, 0), "pinch can zoom out immediately after a keyboard change");
        require(std::abs(simulated.zoom - 2.8) < 0.001, "shared keyboard/pinch scale");
        const auto beforePointer = simulated;
        cursor = {320, 200};
        const auto expected = pinch::anchoredView(3.1, pinch::anchorAt(beforePointer, {320, 200}),
            {static_cast<double>(GetSystemMetrics(SM_XVIRTUALSCREEN)), static_cast<double>(GetSystemMetrics(SM_YVIRTUALSCREEN)),
             static_cast<double>(GetSystemMetrics(SM_CXVIRTUALSCREEN)), static_cast<double>(GetSystemMetrics(SM_CYVIRTUALSCREEN))});
        require(zoom.target(3.1) && zoom.tick(16, 0), "pointer can move while pinching");
        require(simulated.x == expected.x && simulated.y == expected.y,
                "moving pointer updates the pinch focal point without a stale-position jump");
        simulated = {4, 0, 0};
        require(zoom.resetToNormal() && simulated.zoom == 1, "emergency reset works even after external changes");
    }
    {
        HostFixture fixture(4);
        auto& record = fixture.record; auto& host = fixture.host;
        runtime::HostTestAccess::input(host, 120, 4, 84);
        require(runtime::HostTestAccess::active(host), "the host accepts a wheel target from the current revision");
        const double wheelGoal = runtime::HostTestAccess::goal(host);
        runtime::HostTestAccess::tick(host, 84);
        runtime::HostTestAccess::tick(host, 100);
        require(simulated.zoom > 2 && simulated.zoom < wheelGoal, "the first wheel sample makes visible progress immediately");
        runtime::HostTestAccess::tick(host, 116);
        runtime::HostTestAccess::tick(host, 132);
        require(std::abs(simulated.zoom - wheelGoal) < 0.001, "the host delivers its full decimal wheel target");
        runtime::HostTestAccess::cancel(host);
        const LONG cancelledEpoch = record.inputRevision;
        runtime::HostTestAccess::input(host, 120, 4, 140);
        require(!runtime::HostTestAccess::active(host) && record.inputRevision == cancelledEpoch,
                "a wheel message queued before pinch or reset cannot restart cancelled motion");
        record.shellMask = 1;
        runtime::HostTestAccess::input(host, 120, cancelledEpoch, 150);
        require(runtime::HostTestAccess::active(host), "a fresh wheel request remains available while Task View is displayed");
        record.shellMask = 0;
        runtime::HostTestAccess::input(host, 120, record.inputRevision, 160);
        InterlockedIncrement(&record.inputRevision);
        runtime::HostTestAccess::tick(host, 176);
        require(!runtime::HostTestAccess::active(host) && !record.wheelActive,
                "an external keyboard revision cancels the host animation before it publishes another wheel frame");
        runtime::HostTestAccess::input(host, 120, record.inputRevision, 180);
        InterlockedIncrement(&record.inputRevision);
        const LONG newEpoch = record.inputRevision;
        runtime::HostTestAccess::input(host, 120, newEpoch, 182);
        const double firstGoal = runtime::HostTestAccess::goal(host);
        runtime::HostTestAccess::input(host, 120, newEpoch, 184);
        require(record.inputRevision == newEpoch && runtime::HostTestAccess::goal(host) > firstGoal,
                "several new wheel events after keyboard are not invalidated by cancelling old motion");
        runtime::HostTestAccess::cancel(host);
        runtime::HostTestAccess::input(host, 120, -1, 186);
        require(!runtime::HostTestAccess::active(host), "a queued wake-only event cannot zoom after READY arrives");
        runtime::HostTestAccess::input(host, -120, record.inputRevision, 190);
        for (ULONGLONG now = 206; now <= 1000 && runtime::HostTestAccess::active(host); now += 16)
            runtime::HostTestAccess::tick(host, now);
        require(!runtime::HostTestAccess::active(host) && !record.wheelActive,
                "host wheel trajectory stops once its endpoint is delivered");
    }
    {
        HostFixture fixture(0);
        auto& host = fixture.host;
        queryFails = true;
        runtime::HostTestAccess::resume(host, 1000);
        require(!runtime::HostTestAccess::sessionActive(host), "resume query failure preserves an inactive session");
        queryFails = false;
        runtime::HostTestAccess::refresh(host, 2100);
        require(runtime::HostTestAccess::sessionActive(host), "session query retries after resume even without a later unlock notification");
        queryFlags = -1;
        runtime::HostTestAccess::resume(host, 3000);
        require(!runtime::HostTestAccess::sessionActive(host), "unknown lock flags do not mark the session snapshot valid");
        queryFlags = WTS_SESSIONSTATE_UNLOCK;
        runtime::HostTestAccess::refresh(host, 4100);
        require(runtime::HostTestAccess::sessionActive(host), "unknown lock flags retain the session recovery retry");
    }
    {
        const auto profile = binary_profiles::profiles[0];
        std::vector<BYTE> image(profile.identity.imageSize);
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image.data());
        dos->e_magic = IMAGE_DOS_SIGNATURE; dos->e_lfanew = 0x80;
        auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image.data() + 0x80);
        nt->Signature = IMAGE_NT_SIGNATURE; nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
        nt->FileHeader.NumberOfSections = 2; nt->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER64);
        nt->FileHeader.TimeDateStamp = profile.identity.timestamp;
        nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        nt->OptionalHeader.SizeOfImage = profile.identity.imageSize;
        nt->OptionalHeader.SizeOfHeaders = 4096; nt->OptionalHeader.NumberOfRvaAndSizes = 16;
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG] = {0x1200, sizeof(IMAGE_DEBUG_DIRECTORY)};
        auto* sections = IMAGE_FIRST_SECTION(nt);
        sections[0].VirtualAddress = 0x2000; sections[0].Misc.VirtualSize = 0x90000;
        sections[0].Characteristics = IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ;
        sections[1].VirtualAddress = 0x100000; sections[1].Misc.VirtualSize = 0x10000;
        sections[1].Characteristics = IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
        auto* debug = reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(image.data() + 0x1200);
        debug->Type = IMAGE_DEBUG_TYPE_CODEVIEW; debug->SizeOfData = 24; debug->AddressOfRawData = 0x1300;
        auto* data = image.data() + 0x1300;
        data[0]='R'; data[1]='S'; data[2]='D'; data[3]='S';
        std::copy(profile.identity.guid.begin(), profile.identity.guid.end(), data + 4); data[20] = 1;
        const auto module = reinterpret_cast<HMODULE>(image.data());
        void* targets[12]{};
        require(binary_profiles::resolve(module, binary_profiles::Kind::Magnifier, targets, 12) &&
                targets[0] == image.data() + profile.rvas[0], "an exact verified image resolves its offline profile without symbols");
        data[4] ^= 1;
        targets[0] = nullptr;
        require(!binary_profiles::resolve(module, binary_profiles::Kind::Magnifier, targets, 12) && !targets[0],
                "a changed CodeView identity never reuses offsets from a previous Windows binary");
        data[4] ^= 1; data[20] = 2;
        require(!binary_profiles::resolve(module, binary_profiles::Kind::Magnifier, targets, 12), "changed PDB age invalidates the whole offline profile");
        data[20] = 1; nt->FileHeader.TimeDateStamp ^= 1;
        require(!binary_profiles::resolve(module, binary_profiles::Kind::Magnifier, targets, 12), "changed PE timestamp invalidates offline offsets");
        nt->FileHeader.TimeDateStamp ^= 1;
        sections[0].Characteristics = IMAGE_SCN_MEM_READ;
        require(!binary_profiles::resolve(module, binary_profiles::Kind::Magnifier, targets, 12), "a function RVA in nonexecutable memory cannot become a hook target");
        require(!binary_profiles::permitted(module, profile.identity.imageSize + 4, false), "profile RVA validation rejects out-of-image addresses");
        require(binary_profiles::permitted(module, 0x100000, true) && !binary_profiles::permitted(module, 0x100001, true),
                "data targets require writable aligned storage");
        debug->AddressOfRawData = profile.identity.imageSize - 8;
        require(!binary_profiles::identify(module), "truncated CodeView records cannot be read outside the image");
        sections[0].Characteristics = IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ;
        sections[0].VirtualAddress = 0x2000;
        sections[0].Misc.VirtualSize = 0x100;
        BYTE* fn = image.data() + 0x2010;
        fn[0] = 0x48; fn[1] = 0x83; fn[2] = 0xEC; fn[3] = 0x28;
        fn[4] = 0xBA; fn[5] = 0xEB; fn[6] = 0xFF; fn[7] = 0xFF; fn[8] = 0xFF; // mov edx, -21
        require(binary_profiles::readsWindowUserData(fn, module),
                "symbol WndProc reading GWLP_USERDATA via edx passes prologue check");
        fn[4] = 0x41; fn[5] = 0xB8; fn[6] = 0xEB; fn[7] = 0xFF; fn[8] = 0xFF; fn[9] = 0xFF; // mov r8d, -21
        require(binary_profiles::readsWindowUserData(fn, module),
                "symbol WndProc reading GWLP_USERDATA via r8d passes prologue check");
        fn[4] = 0x90; fn[5] = 0x90;
        require(!binary_profiles::readsWindowUserData(fn, module),
                "arbitrary executable function without GWLP_USERDATA is rejected");
        // Real Windows 11 MagnifierUI::s_WindowProc puts mov edx, -21 at offset +0x62 (byte 98).
        std::fill_n(fn, 0x80, static_cast<BYTE>(0x90));
        fn[0x62] = 0xBA; fn[0x63] = 0xEB; fn[0x64] = 0xFF; fn[0x65] = 0xFF; fn[0x66] = 0xFF;
        require(binary_profiles::readsWindowUserData(fn, module),
                "symbol WndProc reading GWLP_USERDATA after a large prologue passes verification");
        fn[0x40] = 0xCC; fn[0x41] = 0xCC; fn[0x42] = 0xCC; fn[0x43] = 0xCC;
        require(!binary_profiles::readsWindowUserData(fn, module),
                "prologue scan stops at inter-function INT3 padding");
        BYTE* nearEnd = image.data() + 0x20FC;
        nearEnd[0] = 0xBA; nearEnd[1] = 0xEB; nearEnd[2] = 0xFF; nearEnd[3] = 0xFF;
        require(!binary_profiles::readsWindowUserData(nearEnd, module),
                "prologue scan never reads past executable section boundary");
        sections[0].Characteristics = IMAGE_SCN_MEM_READ;
        require(!binary_profiles::readsWindowUserData(fn, module),
                "non-executable memory never passes WndProc verification");
    }
    {
        HostFixture fixture(70);
        auto& record = fixture.record; auto& host = fixture.host;
        for (int i=0; i<10000; ++i) bridge::enqueueWheel(&record, 1, 70, 1000);
        require(!runtime::HostTestAccess::active(host), "producer cannot render before the host consumes its bounded mailbox");
        runtime::HostTestAccess::tick(host, 1000);
        const double notch = 1 + pinch::Config{}.wheelStep / 100.0;
        require(record.wheelPacket == 0 && runtime::HostTestAccess::active(host) &&
                std::abs(runtime::HostTestAccess::goal(host) - std::min(16.0, 2 * std::pow(notch, 10000.0 / 120))) < 0.001,
                "host consumes the full free-spin burst once with the configured factor bound");
        runtime::HostTestAccess::tick(host, 1016); runtime::HostTestAccess::tick(host, 1032);
        bridge::enqueueWheel(&record, -1, 70, 1032);
        runtime::HostTestAccess::tick(host, 1032);
        const double beforeReverse = simulated.zoom;
        runtime::HostTestAccess::tick(host, 1048); runtime::HostTestAccess::tick(host, 1064);
        require(simulated.zoom < beforeReverse, "tiny reversal after a large burst responds without old positive momentum");
        runtime::HostTestAccess::cancel(host);
        require(!record.wheelPacket && record.inputRevision != 70, "cancel invalidates and empties queued wheel data");
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1100);
        runtime::HostTestAccess::tick(host, 1301);
        require(!runtime::HostTestAccess::active(host) && !record.wheelPacket,
                "input older than two hundred milliseconds cannot replay after a stall");
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1320);
        record.shellMask = 1; runtime::HostTestAccess::tick(host, 1320);
        require(runtime::HostTestAccess::goal(host) >= beforeReverse && !record.wheelPacket,
                "fresh wheel input in Task View uses the mailbox instead of being discarded");
        record.shellMask = 0;
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1340);
        InterlockedIncrement(&record.inputRevision); runtime::HostTestAccess::tick(host, 1340);
        require(!runtime::HostTestAccess::active(host), "a keyboard revision rejects an old producer packet");
    }
    {
        HostFixture fixture(90);
        auto& record = fixture.record; auto& host = fixture.host;
        record.gateCaps = 0; record.gateReady = 0;
        bridge::enqueueWheel(&record, 120, 90, 1000);
        runtime::HostTestAccess::tick(host, 1000); runtime::HostTestAccess::tick(host, 1016); runtime::HostTestAccess::tick(host, 1032);
        require(simulated.zoom > 2 && !record.gateReady,
                "a missing shell gesture backend does not disable smooth mouse wheel zoom");
        runtime::HostTestAccess::cancel(host);
        record.magnifierReady = 0; record.nativeCaps = 0; record.resolverReasonNative = ERROR_NOT_SUPPORTED;
        const double beforeFallback = simulated.zoom;
        runtime::HostTestAccess::input(host, 120, record.inputRevision, 1100);
        require(!runtime::HostTestAccess::active(host) && simulated.zoom == beforeFallback,
                "an unverified native backend cannot receive a replacement transform from wheel input");
    }
    {
        bridge::Record record{};
        record.magnifierPid = static_cast<LONG>(GetCurrentProcessId()); record.magnifierReady = 1; record.nativeLevel = 30000;
        record.nativeCaps = compatibility::NativeCore;
        runtime::Zoom zoom; simulated = {3, 0, 0};
        zoom.useTestBackend(readView, writeView, readCursor, true); zoom.useTestNativeRecord(&record);
        require(zoom.current() == 3, "test starts with a working native backend");
        record.magnifierReady = 0; record.resolverReasonNative = ERROR_NOT_SUPPORTED;
        require(!zoom.target(4, true) && !zoom.resetToNormal() && zoom.tick(16, 0) && simulated.zoom == 3,
                "backend loss or pause cannot write a public replacement transform over native Windows zoom");
    }
    {
        HostFixture fixture(160);
        auto& record = fixture.record; auto& host = fixture.host;
        record.shellMask = 2; // Showing desktop is telemetry, not Task View.
        runtime::HostTestAccess::input(host, 120, 160, 1000);
        runtime::HostTestAccess::tick(host, 1016); runtime::HostTestAccess::tick(host, 1032);
        require(simulated.zoom > 2,
                "showing desktop keeps smooth wheel zoom available");
        record.shellMask = 3;
        InterlockedIncrement(&record.inputRevision); // Entering Task View invalidates motion captured before its native suspension.
        runtime::HostTestAccess::tick(host, 1048);
        require(!runtime::HostTestAccess::active(host) && !record.wheelActive,
                "entering Task View invalidates the previous wheel trajectory through its native epoch");
        runtime::HostTestAccess::input(host, 120, record.inputRevision, 1064);
        require(runtime::HostTestAccess::active(host), "explicit fresh wheel input can take over after Task View suspended the old trajectory");
    }
    {
        bridge::Record record{};
        record.magnifierPid = static_cast<LONG>(GetCurrentProcessId());
        record.magnifierReady = 1; record.nativeCaps = compatibility::NativeCore | compatibility::NativeWheel;
        record.nativeLevel = 10000; record.zoomRevision = 17;
        runtime::Zoom zoom; simulated = {1, 0, 0};
        zoom.useTestBackend(readView, writeView, readCursor, true); zoom.useTestNativeRecord(&record);
        const unsigned writesBefore = transformWrites;
        zoom.tick(0, 0);
        require(zoom.target(1.0005, true, bridge::InputSource::Wheel) && record.requestedLevel == 10005 && record.requestSource == static_cast<LONG>(bridge::InputSource::Wheel),
                "UI readiness at one hundred percent can enqueue the first fine wheel request before a renderer exists");
        const LONG wheelSequence = record.requestedSequence;
        require(zoom.target(1.25, true) && record.requestedSequence != wheelSequence && record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch),
                "switching from wheel to pinch updates the native source instead of retaining the old wheel tag");
        require(zoom.resetToNormal() && record.pendingCommand == 3 && transformWrites == writesBefore && simulated.zoom == 1,
                "reset with a ready native UI stays on IPC and never writes a replacement fullscreen transform");
        record.magnifierReady = 0; record.nativeCaps = 0; record.resolverReasonNative = ERROR_NOT_SUPPORTED;
        const LONG unsupportedSequence = record.requestedSequence;
        require(!zoom.target(2, true) && !zoom.resetToNormal() && record.requestedSequence == unsupportedSequence && transformWrites == writesBefore,
                "unsupported native core neither enqueues private updates nor falls back to a second magnifier");
    }
    {
        bridge::Record record{};
        record.magnifierPid = static_cast<LONG>(GetCurrentProcessId());
        record.magnifierReady = 1; record.nativeCaps = compatibility::NativeCore;
        record.nativeLevel = 10000; record.overviewSavedLevel = 30000; record.shellMask = 1;
        runtime::Zoom zoom; simulated = {1, 0, 0};
        zoom.useTestBackend(readView, writeView, readCursor, true); zoom.useTestNativeRecord(&record);
        const unsigned writesBefore = transformWrites;
        require(zoom.current() == 3,
                "a pinch starting in Task View adopts the saved global zoom rather than its temporary one hundred percent display");
        record.shellMask = 0;
        require(zoom.current() == 3, "a dismiss signal cannot expose the temporary baseline before the UI restores its saved level");
        record.shellMask = 1;
        zoom.tick(0, 0);
        require(zoom.target(3.1, true, bridge::InputSource::Pinch) && record.requestedLevel == 31000 &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch) && transformWrites == writesBefore,
                "an explicit Task View pinch requests its delta from the saved level through the unified native source");
        record.overviewSavedLevel = 0; record.nativeLevel = 31000; record.shellMask = 0;
        require(zoom.current() == 3.1, "leaving Task View returns the published global level without a stale saved baseline");
    }
    {
        HostFixture fixture(180, {1, 0, 0});
        auto& record = fixture.record; auto& host = fixture.host;
        record.shellMask = 1; record.nativeLevel = 10000; record.overviewSavedLevel = 30000;
        runtime::HostTestAccess::nativeBackend(host, record);
        const unsigned writesBefore = transformWrites;
        runtime::HostTestAccess::input(host, 120, 180, 1000);
        runtime::HostTestAccess::tick(host, 1016); runtime::HostTestAccess::tick(host, 1032);
        require(record.wheelActive && record.requestedLevel > 30000 &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Wheel) && transformWrites == writesBefore,
                "fresh Task View wheel math starts from the saved native level and enqueues its typed source without a public transform");
    }
    {
        HostFixture fixture(200);
        auto& record = fixture.record; auto& host = fixture.host;
        record.magnifierReady = 0; // This test process stays alive, so no real Magnifier launch is attempted.
        runtime::HostTestAccess::input(host, 120, 200, 1000);
        require(!runtime::HostTestAccess::active(host), "cold wheel input waits for the native UI instead of using a public replacement magnifier");
        record.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 1016);
        require(runtime::HostTestAccess::goal(host) > 2,
                "a bounded first wheel notch is delivered once the native UI becomes ready");
    }
    {
        HostFixture fixture(210);
        auto& record = fixture.record; auto& host = fixture.host;
        record.magnifierReady = 0;
        runtime::HostTestAccess::input(host, 120, 210, 1000);
        runtime::HostTestAccess::input(host, 1, 210, 3000); // No host frame ran while the old intent expired.
        record.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 3016);
        require(runtime::HostTestAccess::goal(host) > 2 && runtime::HostTestAccess::goal(host) < 2.02,
                "fresh fine input after a cold-start stall cannot revive an expired full notch");
    }
    {
        HostFixture fixture(215);
        auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        record.magnifierReady = 0;
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1000);
        runtime::HostTestAccess::tick(fixture.host, 1190);
        record.magnifierReady = 1;
        runtime::HostTestAccess::tick(fixture.host, 2501);
        require(!record.requestedSequence && !runtime::HostTestAccess::active(fixture.host),
                "late receipt cannot extend a startup notch beyond 1500 ms from capture");
    }
    {
        HostFixture fixture(220);
        auto& record = fixture.record; auto& host = fixture.host;
        record.magnifierReady = 0;
        runtime::HostTestAccess::input(host, 120, 220, 1000);
        runtime::HostTestAccess::cancel(host); // A pinch, reset or session transition takes priority.
        record.magnifierReady = 1;
        runtime::HostTestAccess::tick(host, 1016);
        require(!runtime::HostTestAccess::active(host) && !record.wheelActive,
                "a cancelled cold wheel intent cannot reappear when the native UI becomes ready");
    }
    {
        HostFixture fixture(190, {1, 0, 0}); prepareColdPinch(fixture);
        auto& record = fixture.record; auto& host = fixture.host;
        const unsigned writesBefore = transformWrites;
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.02), 1016);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.04), 1032);
        require(runtime::HostTestAccess::seedPending(host, pinchDevice) && record.requestedSequence == 0,
                "a first cold pinch stores one intent without writing to an unavailable native backend");
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.08), 1048);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.12), 1064);
        record.magnifierReady = 1; runtime::HostTestAccess::tick(host, 1100);
        const LONG seed = record.requestedLevel;
        require(record.requestedSequence == 1 && record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch) &&
                std::abs(seed / 10000.0 - 1.04 / 1.02) < 0.0001 && !runtime::HostTestAccess::seedPending(host, pinchDevice) &&
                transformWrites == writesBefore,
                "READY timer delivers only the first precise cold intent even when fingers stay still after unrendered travel");
        runtime::HostTestAccess::tick(host, 1110);
        require(record.requestedSequence == 1, "an idle timer cannot resend the cold pinch seed");
        record.nativeLevel = seed; record.appliedSequence = record.requestedSequence; InterlockedIncrement(&record.zoomRevision);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.13), 1116);
        require(record.requestedLevel > seed && record.requestedLevel < seed * 1.03,
                "the next live HID delta adopts the seed and does not replay the waiting gesture's total spread");
    }
    {
        HostFixture fixture(191, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 1100);
        require(fixture.record.requestedLevel == 10300 && fixture.record.requestedSequence == 1,
                "a large first cold pinch is bounded to three percent rather than replayed at full travel");
    }
    {
        HostFixture fixture(201, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        auto& record = fixture.record;
        auto& host = fixture.host;
        record.magnifierReady = 1;
        InterlockedIncrement(&record.zoomRevision); // Change the native revision after the host sampled it.
        runtime::HostTestAccess::deliverSeed(host, 1050);
        require(runtime::HostTestAccess::seedPending(host, pinchDevice) && record.requestedSequence == 0,
                "a stale native revision retains the cold pinch until it can publish");
        runtime::HostTestAccess::tick(host, 1100);
        runtime::HostTestAccess::tick(host, 1110);
        require(!runtime::HostTestAccess::seedPending(host, pinchDevice) &&
                record.requestedSequence == 1 && record.requestedLevel == 10300 &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Pinch),
                "rebasing publishes the original cold pinch exactly once");
    }
    {
        HostFixture fixture(192, {2, 0, 0}); prepareColdPinch(fixture);
        runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(0.9), 1016);
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 1100);
        require(std::abs(fixture.record.requestedLevel / 10000.0 - 2 / 1.03) < 0.0001,
                "a contracting cold pinch retains its direction and the same multiplicative precision bound");
    }
    {
        HostFixture fixture(193, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        runtime::HostTestAccess::frame(fixture.host, pinchDevice, {}, 1032);
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 1100);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "lifting the fingers before READY clears the cold intent without zooming later");
    }
    {
        HostFixture fixture(194, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        runtime::HostTestAccess::cancel(fixture.host);
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 1100);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "a reset or another input that invalidates wheel ownership also clears pending pinch intent");
    }
    {
        HostFixture fixture(195, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        runtime::HostTestAccess::restart(fixture.host);
        fixture.record.magnifierReady = 1;
        runtime::HostTestAccess::frame(fixture.host, pinchDevice, pinchContacts(1.1), 1100);
        runtime::HostTestAccess::tick(fixture.host, 1116);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "an exit/reset waits for a genuine finger release and cannot resurrect a cold pinch after Win Esc");
    }
    {
        HostFixture fixture(195, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        auto& host = fixture.host;
        const HANDLE second = reinterpret_cast<HANDLE>(0x22);
        runtime::HostTestAccess::restart(host);
        fixture.record.magnifierReady = 1;
        runtime::HostTestAccess::frame(host, second, {}, 1032);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1048);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.2), 1064);
        require(host.statistics().pinches == 1 && fixture.record.requestedSequence == 0,
                "release on a different touchpad cannot revive a cancelled three-finger pinch");
        runtime::HostTestAccess::frame(host, second, pinchContacts(1), 1080);
        runtime::HostTestAccess::frame(host, second, pinchContacts(1.1), 1096);
        require(host.statistics().pinches == 2 && fixture.record.requestedSequence > 0,
                "a fresh pinch on a second touchpad works while the first one awaits release");
        runtime::HostTestAccess::frame(host, second, {}, 1112);
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 1128);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1144);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1160);
        require(host.statistics().pinches == 3, "the original touchpad accepts fresh gestures after its own release");
    }
    {
        HostFixture fixture(195, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        auto& host = fixture.host;
        runtime::HostTestAccess::lock(host);
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 1032);
        runtime::HostTestAccess::frame(host, reinterpret_cast<HANDLE>(0x22), {{1, {50, 30}}}, 1048);
        runtime::HostTestAccess::unlock(host);
        fixture.record.magnifierReady = 1;
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1064);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1080);
        require(host.statistics().pinches == 2 && fixture.record.requestedSequence > 0,
                "a release while locked is remembered despite a resting finger on a different touchpad");
    }
    {
        HostFixture fixture(195, {1, 0, 0}); prepareColdPinch(fixture);
        auto& host = fixture.host;
        runtime::HostTestAccess::lock(host);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1000);
        runtime::HostTestAccess::unlock(host);
        fixture.record.magnifierReady = 1;
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1016);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.2), 1032);
        require(host.statistics().pinches == 0 && !fixture.record.requestedSequence,
                "a gesture that started while locked cannot become a zoom when the session unlocks");
        runtime::HostTestAccess::frame(host, pinchDevice, {}, 1048);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1), 1064);
        runtime::HostTestAccess::frame(host, pinchDevice, pinchContacts(1.1), 1080);
        require(host.statistics().pinches == 1, "lifting after unlock enables the first fresh pinch");
    }
    {
        HostFixture fixture(196, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        InterlockedIncrement(&fixture.record.nativeCommands); fixture.record.magnifierReady = 1;
        runtime::HostTestAccess::tick(fixture.host, 1100);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "a newer native keyboard command wins over a cold pinch intent");
    }
    {
        HostFixture fixture(197, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 2517);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "cold pinch intent expires after fifteen hundred milliseconds");
    }
    {
        HostFixture fixture(198, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        runtime::HostTestAccess::activeDevice(fixture.host, reinterpret_cast<HANDLE>(0x22));
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 1100);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "a cold intent cannot migrate from its original active device to a different touchpad");
    }
    {
        HostFixture fixture(199, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        runtime::HostTestAccess::lock(fixture.host);
        fixture.record.magnifierReady = 1; runtime::HostTestAccess::tick(fixture.host, 1100);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "locking the session cancels cold pinch intent before any native view can appear");
    }
    {
        HostFixture fixture(200, {1, 0, 0}); prepareColdPinch(fixture); beginColdPinch(fixture);
        fixture.record.nativeViewMode = 3; runtime::HostTestAccess::tick(fixture.host, 1050);
        fixture.record.nativeViewMode = 2; fixture.record.magnifierReady = 1;
        runtime::HostTestAccess::tick(fixture.host, 1100);
        require(!runtime::HostTestAccess::seedPending(fixture.host, pinchDevice) && fixture.record.requestedSequence == 0,
                "a lens-mode transition cannot carry an old cold intent into a later fullscreen view");
    }
    // Fake foreground endpoints exercise asynchronous GUI activation without
    // enumerating, focusing, restoring or sending input to desktop windows.
    runtime::WindowSwitcherTestAccess::fake();
    {
        resetWindows(); runtime::WindowSwitcher backend;
        require(backend.request(-1, 1000).state == runtime::WindowActivation::Confirmed && foreground == reinterpret_cast<HWND>(2), "window next confirms B");
        windowList = {2, 1, 3};
        require(backend.request(-1, 1016).state == runtime::WindowActivation::Confirmed && foreground == reinterpret_cast<HWND>(3), "window next continues C despite MRU reordering");
        windowList = {3, 2, 1};
        backend.request(-1, 1032);
        require(foreground == reinterpret_cast<HWND>(1), "three window forward cycle wraps A");
        backend.request(1, 1048); require(foreground == reinterpret_cast<HWND>(3), "reverse immediately selects previous C");
        backend.request(1, 1064); require(foreground == reinterpret_cast<HWND>(2), "reverse continues B rather than bouncing two apps");
    }
    {
        resetWindows(ActivationMode::Reject); runtime::WindowSwitcher backend;
        require(backend.request(-1, 1000).state == runtime::WindowActivation::Failed, "rejected activation reports failure");
        windowList = {1, 3, 2}; activationMode = ActivationMode::Immediate;
        require(backend.request(-1, 1032).state == runtime::WindowActivation::Confirmed && foreground == reinterpret_cast<HWND>(2), "failed focus never advances cycle or skips candidate");
    }
    {
        resetWindows(ActivationMode::Deferred); runtime::WindowSwitcher backend;
        const auto first = backend.request(-1, 1000);
        require(first.state == runtime::WindowActivation::Pending && foreground == reinterpret_cast<HWND>(1), "accepted asynchronous activation waits for real foreground");
        require(backend.request(-1, 1016).state == runtime::WindowActivation::Busy && windowRequests == 1, "pending focus prevents another activation dispatch");
        foreground = requestedWindow;
        require(backend.status(first.ticket, 1032) == runtime::WindowActivation::Confirmed, "later foreground confirmation commits pending candidate");
        backend.request(-1, 1048); require(requestedWindow == reinterpret_cast<HWND>(3), "confirmed deferred switch proceeds to third window");
    }
    {
        resetWindows(ActivationMode::Deferred); runtime::WindowSwitcher backend;
        const auto first = backend.request(-1, 1000);
        require(backend.status(first.ticket, 1150) == runtime::WindowActivation::Failed, "unconfirmed activation expires after bounded wait");
        backend.request(-1, 1151); require(requestedWindow == reinterpret_cast<HWND>(2), "timeout retries same window without advancing cycle");
    }
    {
        resetWindows(); runtime::WindowSwitcher backend; HostFixture fixture(210);
        runtime::HostTestAccess::windows(fixture.host, backend);
        const auto writes = transformWrites;
        bridge::enqueueWindowWheel(&fixture.record, -240, 1000);
        runtime::HostTestAccess::tick(fixture.host, 1000);
        require(windowRequests == 1 && foreground == reinterpret_cast<HWND>(2) && runtime::HostTestAccess::windowPending(fixture.host, 1000) == 1, "aggregated first notch dispatches one window per frame");
        runtime::HostTestAccess::tick(fixture.host, 1016);
        require(windowRequests == 2 && foreground == reinterpret_cast<HWND>(3) && !runtime::HostTestAccess::windowPending(fixture.host, 1016), "second aggregated notch dispatches without another wheel event");
        require(transformWrites == writes, "window cycling does not write zoom transforms");
    }
    {
        resetWindows(); runtime::WindowSwitcher backend; HostFixture fixture(211);
        runtime::HostTestAccess::windows(fixture.host, backend);
        bridge::enqueueWindowWheel(&fixture.record, -360, 2000); runtime::HostTestAccess::tick(fixture.host, 2000);
        bridge::enqueueWindowWheel(&fixture.record, 120, 2016); runtime::HostTestAccess::tick(fixture.host, 2016);
        require(windowRequests == 2 && foreground == reinterpret_cast<HWND>(1) && !runtime::HostTestAccess::windowPending(fixture.host, 2016), "direction reversal drops older queued steps and switches back immediately");
    }
    {
        resetWindows(ActivationMode::Deferred); runtime::WindowSwitcher backend; HostFixture fixture(212);
        runtime::HostTestAccess::windows(fixture.host, backend);
        bridge::enqueueWindowWheel(&fixture.record, -240, 3000); runtime::HostTestAccess::tick(fixture.host, 3000);
        runtime::HostTestAccess::tick(fixture.host, 3016);
        require(windowRequests == 1 && runtime::HostTestAccess::windowPending(fixture.host, 3016) == 2, "host retains all steps while foreground activation is pending");
        foreground = requestedWindow; runtime::HostTestAccess::tick(fixture.host, 3032);
        require(windowRequests == 2 && requestedWindow == reinterpret_cast<HWND>(3) && runtime::HostTestAccess::windowPending(fixture.host, 3032) == 1, "host confirms first then dispatches second asynchronous step exactly once");
        foreground = requestedWindow; runtime::HostTestAccess::tick(fixture.host, 3048);
        require(!runtime::HostTestAccess::windowPending(fixture.host, 3048) && windowRequests == 2, "second foreground acknowledgement drains two-notch queue");
    }
    {
        resetWindows(); runtime::WindowSwitcher backend; HostFixture fixture(212);
        runtime::HostTestAccess::windows(fixture.host, backend);
        bridge::enqueueWindowWheel(&fixture.record, -240, 1000);
        runtime::HostTestAccess::tick(fixture.host, 1190);
        require(windowRequests == 1, "a late frame can still dispatch a fresh window-switch notch");
        runtime::HostTestAccess::tick(fixture.host, 1210);
        require(windowRequests == 1 && !runtime::HostTestAccess::windowPending(fixture.host, 1210),
                "remaining window switches expire from capture even if the host consumed the burst late");
    }
    {
        HostFixture fixture(212, {1, 0, 0}); auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        record.pendingCommand = 1;
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1000);
        runtime::HostTestAccess::tick(fixture.host, 1190);
        require(!record.requestedSequence && runtime::HostTestAccess::active(fixture.host),
                "a native command can hold a fresh wheel movement before submission");
        record.pendingCommand = 0;
        runtime::HostTestAccess::tick(fixture.host, 1210);
        require(!record.requestedSequence && !runtime::HostTestAccess::active(fixture.host),
                "unblocking the native renderer cannot replay wheel input over 200 ms after capture");
        bridge::enqueueWheel(&record, 120, record.inputRevision, 1211);
        runtime::HostTestAccess::tick(fixture.host, 1211);
        require(record.requestedSequence == 1, "a fresh wheel tick still zooms after a stale movement expired");
    }
    {
        HostFixture fixture(210, {1, 0, 0}); auto& record = fixture.record; auto& host = fixture.host;
        runtime::HostTestAccess::nativeBackend(host, record);
        const unsigned writesBefore = transformWrites;
        const LONG expected = 10000 + 100 * pinch::Config{}.wheelStep;
        bridge::enqueueWheel(&record, 120, 210, 1000); runtime::HostTestAccess::tick(host, 1000);
        require(record.requestedSequence == 1 && record.requestedLevel > 10000 && record.requestedLevel < expected &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Wheel) && transformWrites == writesBefore,
                "even a same-clock first wheel event publishes immediate proportional movement");
        runtime::HostTestAccess::tick(host, 1016); runtime::HostTestAccess::tick(host, 1032);
        const LONG lastSequence = record.requestedSequence;
        require(record.requestedLevel == expected && !runtime::HostTestAccess::active(host),
                "the exact wheel goal is submitted within 32 milliseconds");
        for (unsigned time = 1048; time <= 1256; time += 16) runtime::HostTestAccess::tick(host, time);
        require(record.requestedSequence == lastSequence && record.requestedLevel == expected,
                "an input-free interval schedules no residual wheel motion after the deadline");
    }
    {
        HostFixture fixture(211, {1, 0, 0}); auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        bridge::enqueueWheel(&record, 1, 211, 1001); runtime::HostTestAccess::tick(fixture.host, 1000);
        require(runtime::HostTestAccess::goal(fixture.host) > 1 && !record.wheelPacket,
                "a fresh producer timestamp one millisecond after the sampled frame is not discarded");
        const auto expected = std::llround(std::pow(1 + pinch::Config{}.wheelStep / 100.0, 1.0 / 120) * 10000);
        require(record.requestedSequence == 1 && record.requestedLevel >= 10000 && record.requestedLevel <= expected,
                "a concurrent fresh fractional delta does not receive an artificial first jump");
        runtime::HostTestAccess::tick(fixture.host, 1032);
        require(record.requestedLevel == expected, "short interpolation preserves the entire fractional delta");
    }
    {
        HostFixture fixture(212, {1.25, 0, 0}); auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        const double notch = 1 + pinch::Config{}.wheelStep / 100.0;
        bridge::enqueueWheel(&record, 120, 212, 1000); runtime::HostTestAccess::tick(fixture.host, 1000);
        runtime::HostTestAccess::tick(fixture.host, 1016); runtime::HostTestAccess::tick(fixture.host, 1032);
        const LONG forward = record.requestedLevel;
        bridge::enqueueWheel(&record, -1, 212, 1033); runtime::HostTestAccess::tick(fixture.host, 1048);
        require(record.requestedLevel < forward && record.nativeLevel == 12500 &&
                std::abs(runtime::HostTestAccess::goal(fixture.host) - 1.25 * std::pow(notch, 119.0 / 120)) < 0.0001,
                "reversal uses the last submitted goal without waiting for the native renderer");
        bridge::enqueueWheel(&record, 240, 212, 1050); runtime::HostTestAccess::tick(fixture.host, 1064);
        runtime::HostTestAccess::tick(fixture.host, 1096);
        require(record.requestedLevel == std::llround(1.25 * std::pow(notch, 359.0 / 120) * 10000),
                "successive wheel frames preserve every accepted delta through native ACK delay");
    }
    {
        HostFixture fixture(217, {1, 0, 0}); auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        bridge::enqueueWheel(&record, 120, 217, 1000); runtime::HostTestAccess::tick(fixture.host, 1016);
        InterlockedIncrement(&record.inputRevision); InterlockedIncrement(&record.zoomRevision); record.nativeLevel = 20000;
        bridge::enqueueWheel(&record, 1, record.inputRevision, 1050); runtime::HostTestAccess::tick(fixture.host, 1066);
        require(record.requestedLevel > 20000 && record.requestedLevel < 20200,
                "a fresh wheel target after a keyboard epoch starts at the new native base");
    }
    {
        HostFixture fixture(230, {1, 0, 0}); auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        const double notch = 1 + pinch::Config{}.wheelStep / 100.0;
        bridge::enqueueWheel(&record, 960, 230, 1000);
        bridge::enqueueWheel(&record, 720, 230, 1001);
        bridge::enqueueWheel(&record, -60, 230, 1002);
        runtime::HostTestAccess::tick(fixture.host, 1016);
        const auto expected = std::llround(std::min(16.0, std::pow(notch, 13.5)) * 10000);
        require(record.requestedSequence == 1 && record.requestedLevel > 10000 && record.requestedLevel < expected &&
                record.requestSource == static_cast<LONG>(bridge::InputSource::Wheel),
                "the host starts following a signed free-spin batch on its first frame");
        runtime::HostTestAccess::tick(fixture.host, 1032); runtime::HostTestAccess::tick(fixture.host, 1048);
        require(record.requestedLevel == expected, "free-spin interpolation preserves input beyond the former rate cap");
        const LONG lastSequence = record.requestedSequence;
        record.nativeLevel = record.requestedLevel; record.appliedSequence = record.requestedSequence;
        runtime::HostTestAccess::tick(fixture.host, 1064); runtime::HostTestAccess::tick(fixture.host, 1080);
        require(record.requestedSequence == lastSequence && !runtime::HostTestAccess::active(fixture.host) && !record.wheelActive,
                "a free-spin batch ends once it is acknowledged");
    }
    {
        HostFixture fixture(240, {1, 0, 0}); auto& record = fixture.record;
        runtime::HostTestAccess::nativeBackend(fixture.host, record);
        runtime::HostTestAccess::resetMouse(fixture.host);
        require(record.enabled == 1, "resetting from mouse preserves touchpad gate enabled state");
        runtime::HostTestAccess::lock(fixture.host);
        require(record.enabled == 0, "locking the session disables the touchpad gate");
        runtime::HostTestAccess::unlock(fixture.host);
        require(record.enabled == 1, "unlocking the session restores the touchpad gate without waiting for HID");
        pinch::Config noTouchpad; noTouchpad.touchpadControls = false;
        HostFixture disabledFixture(241, {1, 0, 0}, noTouchpad);
        runtime::HostTestAccess::restart(disabledFixture.host);
        require(disabledFixture.record.enabled == 0, "touchpad opt-out keeps the touchpad gate disabled across resets");
    }
    if (argc != 2) {
        std::cerr << "Usage: runtime-tests path-to-mod.dll\n";
        return 2;
    }
    // Map only. Never resolve imports or execute DllMain/callbacks in tests.
    const HMODULE mod = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    require(mod != nullptr, "map compiled x64 mod without executing it");
    for (const char* symbol : {"InternalWhModPtr", "_Z10Wh_ModInitv", "_Z15Wh_ModAfterInitv",
                               "_Z21Wh_ModSettingsChangedPi", "_Z12Wh_ModUninitv"}) {
        require(GetProcAddress(mod, symbol) != nullptr, symbol);
    }
    FreeLibrary(mod);
    std::cout << checks << " runtime/ABI checks passed; desktop unchanged\n";
}
