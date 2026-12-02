#define PINCH_ZOOM_CORE_TEST
#include "../mods/kde-pinch-zoom.wh.cpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
int passed = 0;
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
void near(double a, double b, double epsilon = 0.00001) {
    require(std::abs(a - b) < epsilon, "unexpected numeric result");
}
template<class F> void test(const char* name, F run) {
    try {
        run();
        ++passed;
        std::cout << "PASS " << name << '\n';
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << name << ": " << e.what() << '\n';
        std::exit(1);
    }
}
std::vector<pinch::Contact> fingers(double scale = 1, double dx = 0, double dy = 0) {
    return {{11, {50 - 15 * scale + dx, 30 + dy}},
            {22, {50 + dx, 30 + dy}},
            {33, {50 + 15 * scale + dx, 30 + dy}}};
}
pinch::Config config = [] { pinch::Config value; value.acceleration = 0; value.maxZoom = 4; return value; }();
}

int main() {
    test("quick menu preferences override only explicit choices and reset to current Windhawk settings", [] {
        struct Store {
            std::array<int, 6> values{-1, -1, -1, -1, -1, -1};
            bool writable = true;
            int read(menu_settings::Field field) const { return values[static_cast<int>(field)]; }
            bool write(menu_settings::Field field, int value) {
                if (!writable) return false;
                values[static_cast<int>(field)] = value;
                return true;
            }
            bool clear() { if (!writable) return false; values.fill(-1); return true; }
        } store;
        using enum quick_menu::Command;
        pinch::Config base;
        base.mouseControls = false;
        base.disableReading = false;
        base.keyboardStep = 35;
        base.menuBorder = 3;
        auto effective = [&] { auto result = base; menu_settings::apply(result, store); return result; };
        auto save = [&](quick_menu::Command command) { return menu_settings::save(command, effective(), store); };
        require(effective() == base, "empty store replaces Windhawk defaults");
        require(save(ToggleMouse) && effective().mouseControls, "mouse toggle ignored its effective state");
        base.keyboardStep = 41;
        require(effective().keyboardStep == 41 && effective().menuBorder == 3, "unrelated defaults were copied");
        require(save(ToggleMouse) && !effective().mouseControls && save(ToggleReading) && effective().disableReading,
                "reading suppression depends on mouse controls");
        require(save(ToggleTouchpad) && !effective().touchpadControls, "touchpad preference was not applied");
        const quick_menu::Command borders[] = {BorderOff, BorderRed, BorderBlue, BorderYellow};
        for (int i = 0; i < 4; ++i) require(save(borders[i]) && effective().menuBorder == i, "border choice did not persist");
        const std::pair<quick_menu::Command, int> steps[] = {{KeyboardSystem, 0}, {Keyboard10, 10}, {Keyboard25, 25}, {Keyboard50, 50}};
        for (auto [command, value] : steps) require(save(command) && effective().keyboardStep == value, "keyboard step did not persist");
        const auto managed = effective();
        require(save(ToggleWindowsControls) && !effective().keyboardInterop && effective().keyboardStep == 50,
                "using only Windows controls is persistent without losing the saved keyboard increment");
        require(save(ToggleWindowsControls) && effective() == managed,
                "leaving Windows-only controls restores all retained choices");
        const auto saved = store.values;
        require(!save(ZoomIn) && !save(WindowsSettings) && store.values == saved, "non-preference command changed storage");
        store.writable = false;
        require(!save(BorderOff) && !save(ResetPreferences) && store.values == saved, "failed writes changed effective settings");
        store.writable = true;
        require(save(ResetPreferences) && effective() == base && save(ResetPreferences), "reset did not return to current Windhawk defaults");
        store.values = {-2, 4, 8, 7, 37, 2};
        require(effective() == base, "invalid preferences replaced valid defaults");
    });
    test("spread produces continuous proportional zoom", [] {
        pinch::Recognizer r;
        const auto pending = r.update(fingers(), 0, 1, config);
        near(pending.radius, 15 * std::sqrt(2.0 / 3.0), 0.0001);
        auto result = r.update(fingers(1.1), 16, 1, config);
        require(result.began && result.zoom.has_value(), "pinch not activated");
        near(result.radius, 16.5 * std::sqrt(2.0 / 3.0), 0.0001);
        near(*result.zoom, 1);  // Crossing the threshold must not jump the view.
        result = r.update(fingers(1.25), 32, *result.zoom, config);
        require(!result.began, "pinch began twice");
        near(*result.zoom, 1.25 / 1.1);
    });
    test("contracting zooms out from current magnification", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 2, config);
        near(*r.update(fingers(0.9), 16, 2, config).zoom, 2);
        near(*r.update(fingers(0.8), 32, 2, config).zoom, 2 * 0.8 / 0.9);
    });
    test("translating a held pinch with small radius noise keeps the zoom still", [] {
        pinch::Recognizer r;
        const pinch::Config actual{};
        const auto initial = r.update(fingers(), 0, 2, actual);
        r.update(fingers(1.1), 8, 2, actual);
        const auto moved = r.update(fingers(1.2), 16, 2, actual);
        require(moved.zoom.has_value(), "intentional enlargement was lost");
        const double held = *moved.zoom;
        double minimum = held, maximum = held;
        unsigned updates = 0;
        for (unsigned frame = 1; frame <= 480; ++frame) {
            const double noiseMm = 0.06 * std::sin(frame * 1.57);
            const double scale = 1.2 + noiseMm / initial.radius;
            const auto result = r.update(fingers(scale, frame / 40.0, -frame / 80.0), 16 + frame * 8, held, actual);
            require(result.phase == pinch::Phase::Pinch && !result.began, "translation lost the active pinch");
            if (result.zoom) {
                ++updates;
                minimum = std::min(minimum, *result.zoom);
                maximum = std::max(maximum, *result.zoom);
            }
        }
        std::cout << "Held pinch: " << updates << " updates over 480 frames, peak-to-peak "
                  << (maximum - minimum) * 100 << " percentage points\n";
        require(updates == 0 && minimum == maximum, "sensor noise moved stationary zoom");
        const auto reverse = r.update(fingers(1.17, 12, -6), 3864, held, actual);
        require(reverse.zoom && *reverse.zoom < held, "a deliberate reversal was delayed");
    });
    test("slow cumulative movement survives the active pinch noise band", [] {
        pinch::Recognizer r;
        const auto initial = r.update(fingers(), 0, 2, config);
        r.update(fingers(1.1), 8, 2, config);
        unsigned updates = 0;
        double level = 2;
        for (int frame = 1; frame <= 60; ++frame) {
            const double scale = 1.1 + (0.02 * frame) / initial.radius;
            const auto result = r.update(fingers(scale), 8 + frame * 16, level, config);
            if (result.zoom) { ++updates; level = *result.zoom; }
        }
        const double radiusChange = (level / 2 - 1) * 1.1 * initial.radius;
        require(updates >= 9 && updates <= 12 && std::abs(radiusChange - 1.2) <= 0.100001,
                "slow 0.02 mm steps failed to accumulate proportionally");
    });
    test("resting on one edge of the sensor noise cannot alternate accepted targets", [] {
        pinch::Recognizer r;
        const auto initial = r.update(fingers(), 0, 2, config);
        r.update(fingers(1.1), 8, 2, config);
        const auto high = r.update(fingers(1.2 + 0.06 / initial.radius), 16, 2, config);
        unsigned updates = 0;
        for (unsigned frame = 1; frame <= 480; ++frame) {
            const double noise = frame % 2 ? -0.06 : 0.06;
            const auto result = r.update(fingers(1.2 + noise / initial.radius), 16 + frame * 8, *high.zoom, config);
            if (result.zoom) ++updates;
        }
        require(updates == 0, "sensor extremes caused repeated tiny reversals");
        const auto reverse = r.update(fingers(1.2 - 0.12 / initial.radius), 3864, *high.zoom, config);
        require(reverse.zoom && *reverse.zoom < *high.zoom, "a 0.18 mm reversal must be accepted in its first frame");
    });
    test("zoom is bounded at 100 percent", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        near(*r.update(fingers(0.8), 16, 1, config).zoom, 1);
    });
    test("zoom respects configured maximum", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 3.9, config);
        r.update(fingers(1.1), 16, 3.9, config);
        near(*r.update(fingers(1.2), 32, 3.9, config).zoom, 4);
    });
    test("horizontal swipe does not produce zoom", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        const auto result = r.update(fingers(1, 5), 16, 1, config);
        require(result.phase == pinch::Phase::Swipe && !result.zoom, "swipe became zoom");
    });
    test("all four swipe directions are rejected by zoom", [] {
        for (const auto point : {pinch::Point{6, 0}, {-6, 0}, {0, 6}, {0, -6}}) {
            pinch::Recognizer r;
            r.update(fingers(), 0, 1, config);
            require(r.update(fingers(1, point.x, point.y), 16, 1, config).phase == pinch::Phase::Swipe,
                    "direction not classified as swipe");
        }
    });
    test("swipe remains a swipe until fingers change", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        r.update(fingers(1, 5), 16, 1, config);
        require(!r.update(fingers(1.3, 5), 32, 1, config).zoom, "swipe relabelled as pinch");
    });
    test("small sensor noise is not a pinch", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        require(!r.update(fingers(1.02, 0.1, 0.1), 16, 1, config).zoom, "noise activated zoom");
    });
    test("slight centroid drift is tolerated", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        require(r.update(fingers(1.15, 0.2, -0.3), 16, 1, config).zoom.has_value(), "drifting pinch rejected");
    });
    test("two and four finger gestures never zoom", [] {
        pinch::Recognizer r;
        auto contacts = fingers();
        contacts.pop_back();
        require(!r.update(contacts, 0, 1, config).zoom, "two-finger zoom intercepted");
        contacts = fingers();
        contacts.push_back({44, {70, 45}});
        require(!r.update(contacts, 16, 1, config).zoom, "four-finger gesture intercepted");
    });
    test("full contact ids prevent truncated-id collisions", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        auto contacts = fingers(1.2);
        contacts[0].id += 64;
        require(!r.update(contacts, 16, 1, config).zoom, "changed contact id retained old baseline");
    });
    test("reordered slots preserve contact identity", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        auto contacts = fingers(1.2);
        std::reverse(contacts.begin(), contacts.end());
        require(r.update(contacts, 16, 1, config).zoom.has_value(), "slot order changed gesture");
    });
    test("duplicate contact ids are discarded", [] {
        pinch::Recognizer r;
        auto contacts = fingers();
        contacts[1].id = contacts[0].id;
        require(r.update(contacts, 0, 1, config).phase == pinch::Phase::Idle, "duplicate id accepted");
    });
    test("palms and invalid coordinates reset recognition", [] {
        for (int which = 0; which < 2; ++which) {
            pinch::Recognizer r;
            r.update(fingers(), 0, 1, config);
            auto contacts = fingers(1.2);
            if (which == 0) contacts[0].confident = false;
            else contacts[0].point.x = std::numeric_limits<double>::quiet_NaN();
            require(!r.update(contacts, 16, 1, config).zoom, "invalid contact activated zoom");
        }
    });
    test("lifting fingers ends the gesture", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        r.update(fingers(1.2), 16, 1, config);
        require(r.update({}, 32, 1, config).phase == pinch::Phase::Idle, "lift did not reset");
    });
    test("a stale gesture never resumes with its previous baseline", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        require(!r.update(fingers(1.2), 200, 1, config).zoom, "stale baseline reused");
    });
    test("a sensor jump does not cause a large magnification jump", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        require(r.update(fingers(3), 16, 1, config).phase == pinch::Phase::Rejected, "jump accepted");
    });
    test("degenerate finger geometry does not divide by zero", [] {
        pinch::Recognizer r;
        require(r.update(fingers(0), 0, 1, config).phase == pinch::Phase::Rejected, "zero radius accepted");
    });
    test("pinch can reverse direction without lifting", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 2, config);
        r.update(fingers(1.2), 16, 2, config);
        near(*r.update(fingers(0.9), 32, 2, config).zoom, 2 * 0.9 / 1.2);
    });
    test("parallel HID frame ignores padding slots", [] {
        pinch::FrameAssembler a;
        auto contacts = fingers();
        contacts.push_back({99, {0, 0}, false});
        const auto frame = a.feed({3, 10, contacts}, 0);
        require(frame && frame->contacts.size() == 3, "parallel frame padding not removed");
    });
    test("hybrid HID reports assemble exactly one complete frame", [] {
        pinch::FrameAssembler a;
        const auto contacts = fingers();
        require(!a.feed({3, 10, {contacts[0]}}, 0), "partial frame emitted");
        require(!a.feed({0, 10, {contacts[1]}}, 1), "partial frame emitted");
        const auto frame = a.feed({0, 10, {contacts[2]}}, 2);
        require(frame && frame->contacts.size() == 3, "hybrid frame not assembled");
    });
    test("different devices cannot share a hybrid frame", [] {
        pinch::FrameAssembler a, b;
        const auto contacts = fingers();
        a.feed({3, 10, {contacts[0]}}, 0);
        require(!b.feed({0, 10, {contacts[1], contacts[2]}}, 1), "devices combined");
    });
    test("scan-time changes discard incomplete frames", [] {
        pinch::FrameAssembler a;
        const auto contacts = fingers();
        a.feed({3, 10, {contacts[0]}}, 0);
        require(!a.feed({0, 11, {contacts[1], contacts[2]}}, 1), "scan times combined");
    });
    test("a timestamp first seen in a continuation identifies the whole hybrid frame", [] {
        pinch::FrameAssembler a;
        const auto contacts = fingers();
        require(!a.feed({3, std::nullopt, {contacts[0]}}, 0), "partial frame emitted");
        require(!a.feed({0, 40, {contacts[1]}}, 1), "partial continuation emitted");
        require(!a.feed({0, 41, {contacts[2]}}, 2), "contacts from scans 40 and 41 were joined");
        require(a.feed({3, 42, contacts}, 3).has_value(), "normal input failed to resume");
    });
    test("timing follows the completed frame even when scan times are intermittent", [] {
        pinch::FrameAssembler a;
        pinch::FrameTiming timing;
        const auto contacts = fingers();
        const auto first = a.feed({3, 100, contacts}, 0);
        require(first && first->scan == 100, "initial scan lost");
        timing.advance(first->scan, 1000);
        require(!a.feed({3, std::nullopt, {contacts[0]}}, 1), "partial frame emitted");
        const auto later = a.feed({0, 180, {contacts[1], contacts[2]}}, 2);
        require(later && later->scan == 180, "continuation timestamp lost");
        near(timing.advance(later->scan, 1001), 8);
        const auto unclocked = a.feed({3, std::nullopt, contacts}, 3);
        require(unclocked && !unclocked->scan, "unclocked frame inherited a previous scan");
        near(timing.advance(unclocked->scan, 1010), 9);
        const auto release = a.feed({0, 340, {}}, 4);
        require(release && release->contacts.empty() && release->scan == 340, "release timestamp lost");
        near(timing.advance(release->scan, 1016), 6);
    });
    test("hybrid frame timeout discards missing contacts", [] {
        pinch::FrameAssembler a;
        const auto contacts = fingers();
        a.feed({3, 10, {contacts[0]}}, 0);
        require(!a.feed({0, 10, {contacts[1], contacts[2]}}, 60), "timed out contacts combined");
    });
    test("a new frame replaces an incomplete hybrid frame", [] {
        pinch::FrameAssembler a;
        const auto contacts = fingers();
        a.feed({3, 10, {contacts[0]}}, 0);
        const auto frame = a.feed({3, 11, contacts}, 1);
        require(frame && frame->contacts.size() == 3, "new frame not assembled");
    });
    test("invalid contact counts are bounded", [] {
        pinch::FrameAssembler a;
        require(!a.feed({100000, 10, fingers()}, 0), "unbounded contact count accepted");
    });
    test("an empty HID report releases contacts", [] {
        pinch::FrameAssembler a;
        const auto frame = a.feed({0, 10, {{0, {}, false}}}, 0);
        require(frame && frame->contacts.empty(), "release report ignored");
    });
    test("smoothing is monotonic and independent of frame subdivision", [] {
        const double once = pinch::smooth(1, 2, 32, 40);
        const double twice = pinch::smooth(pinch::smooth(1, 2, 16, 40), 2, 16, 40);
        require(once > 1 && once < 2, "smoothing overshot");
        near(once, twice);
        near(pinch::smooth(1, 2, 16, 0), 2);
    });
    test("100 percent always has zero fullscreen offsets", [] {
        const auto view = pinch::viewAt(1, {500, 500}, {-1920, 0, 3840, 1080});
        require(view.x == 0 && view.y == 0 && view.zoom == 1, "100% retained an offset");
    });
    test("zoom remains anchored at pointer on the primary display", [] {
        const auto view = pinch::viewAt(2, {960, 540}, {0, 0, 1920, 1080});
        require(view.x == 480 && view.y == 270, "wrong fullscreen offset");
    });
    test("negative monitor origins produce negative magnifier offsets", [] {
        const auto view = pinch::viewAt(2, {-960, -540}, {-1920, -1080, 3840, 2160});
        require(view.x == -480 && view.y == -270, "negative virtual origin was lost");
    });
    test("a fixed content point stays under the same display point throughout a pinch", [] {
        const pinch::Desktop desktop{0, 0, 1920, 1080};
        const auto anchor = pinch::anchorAt({1, 0, 0}, {720, 420});
        for (const double scale : {1.1, 1.5, 2.0, 3.0, 1.2}) {
            const auto view = pinch::anchoredView(scale, anchor, desktop);
            near((anchor.content.x - view.x) * scale, anchor.display.x, 1.6);
            near((anchor.content.y - view.y) * scale, anchor.display.y, 1.6);
        }
    });
    test("starting another pinch from an existing zoom does not recenter the viewport", [] {
        const pinch::View original{2, 400, 200};
        const auto anchor = pinch::anchorAt(original, {700, 400});
        const auto view = pinch::anchoredView(2, anchor, {0, 0, 1920, 1080});
        require(view.x == original.x && view.y == original.y, "viewport jumped when a pinch started");
    });
    test("native swipe gate holds an undecided gesture until classification", [] {
        pinch::GestureGate gate;
        require(gate.update(pinch::Phase::Pending) == pinch::GateMode::Pending, "native swipe started too early");
        require(gate.update(pinch::Phase::Pinch) == pinch::GateMode::Suppress, "pinch did not suppress swipe");
    });
    test("a pinch cannot later activate native multitasking", [] {
        pinch::GestureGate gate(pinch::Phase::Pinch);
        require(gate.update(pinch::Phase::Swipe) == pinch::GateMode::Suppress, "pinch changed into native swipe");
        require(gate.finish(pinch::Phase::Idle) == pinch::GateMode::Suppress, "finger lift activated native swipe");
    });
    test("an authoritative late pinch cancels an early native swipe classification", [] {
        pinch::GestureGate gate;
        require(gate.update(pinch::Phase::Swipe) == pinch::GateMode::Forward, "native swipe blocked");
        require(gate.update(pinch::Phase::Pinch) == pinch::GateMode::Suppress, "late pinch leaked into native multitasking");
    });
    test("a short undecided native swipe is forwarded on release", [] {
        pinch::GestureGate gate;
        require(gate.finish(pinch::Phase::Idle) == pinch::GateMode::Forward, "short native swipe lost");
    });
    test("reversing a pinch at 100 percent responds on the next frame", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        r.update(fingers(0.9), 16, 1, config);
        near(*r.update(fingers(0.7), 32, 1, config).zoom, 1);
        require(*r.update(fingers(0.72), 48, 1, config).zoom > 1.02, "lower-bound dead zone");
    });
    test("reversing at the maximum does not require retracing excess finger travel", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 3.9, config);
        r.update(fingers(1.1), 16, 3.9, config);
        near(*r.update(fingers(1.5), 32, 3.9, config).zoom, 4);
        require(*r.update(fingers(1.45), 48, 4, config).zoom < 3.9, "upper-bound dead zone");
    });
    test("a keyboard change rebases an ongoing pinch without losing finger tracking", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        r.update(fingers(1.1), 16, 1, config);
        r.adoptZoom(3);
        near(*r.update(fingers(1.21), 32, 3, config).zoom, 3.3);
    });
    test("fast pinches gain more zoom for the same travel, while slow pinches stay precise", [] {
        auto accelerated = config;
        accelerated.acceleration = 0.35;
        const auto run = [&](int interval) {
            pinch::Recognizer r;
            r.update(fingers(), 0, 1, accelerated);
            r.update(fingers(1.05), interval, 1, accelerated);
            double level = 1;
            for (int i = 1; i <= 8; ++i) {
                const double scale = 1.05 * std::pow(1.02, i);
                level = *r.update(fingers(scale), (i + 1) * interval, level, accelerated, interval).zoom;
            }
            return level;
        };
        const double slow = run(100), fast = run(8);
        near(slow, std::pow(1.02, 8));
        require(fast > slow && fast < std::pow(slow, 1.351), "unbounded or missing acceleration");
    });
    test("acceleration can be disabled", [] {
        auto linear = config;
        linear.acceleration = 0;
        pinch::Recognizer a, b;
        a.update(fingers(), 0, 1, linear); b.update(fingers(), 0, 1, linear);
        a.update(fingers(1.1), 10, 1, linear); b.update(fingers(1.1), 100, 1, linear);
        near(*a.update(fingers(1.3), 20, 1, linear, 10).zoom,
             *b.update(fingers(1.3), 200, 1, linear, 100).zoom);
    });
    test("no timestamp means no spurious acceleration from queued reports", [] {
        auto accelerated = config;
        accelerated.acceleration = 1.5;
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, accelerated);
        r.update(fingers(1.1), 10, 1, accelerated);
        near(*r.update(fingers(1.2), 10, 1, accelerated, 0).zoom, 1.2 / 1.1);
    });
    test("HID scan timestamps preserve velocity when Windows batches input", [] {
        pinch::FrameTiming clock;
        clock.advance(100, 1000);
        near(clock.advance(180, 1000.1), 8);
        near(clock.advance(260, 1000.2), 8);
    });
    test("16-bit scan time wrap is handled", [] {
        pinch::FrameTiming clock;
        clock.advance(65520, 1000);
        near(clock.advance(64, 1001), 8);
    });
    test("reversed pinch is optional and does not change native swipe classification", [] {
        auto reversed = config;
        reversed.invertPinch = true;
        pinch::Recognizer r;
        r.update(fingers(), 0, 2, reversed);
        r.update(fingers(1.1), 16, 2, reversed);
        require(*r.update(fingers(1.21), 32, 2, reversed).zoom < 2, "reverse direction ignored");
    });
    test("there is no artificial 400 percent cap unless configured", [] {
        near(pinch::maximumZoom(0), 4096);
        near(pinch::maximumZoom(400), 4);
        near(pinch::maximumZoom(1200), 12);
        auto unlimited = config;
        unlimited.maxZoom = pinch::maximumZoom(0);
        pinch::Recognizer r;
        r.update(fingers(), 0, 5, unlimited);
        r.update(fingers(1.1), 16, 5, unlimited);
        require(*r.update(fingers(1.2), 32, 5, unlimited).zoom > 5, "hidden legacy cap");
    });
    test("waiting for native startup discards unrendered pinch travel", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        r.update(fingers(1.05), 16, 1, config);
        for (int i = 1; i <= 8; ++i) {
            r.update(fingers(1.05 + i * 0.04), 16 + i * 16, 1, config);
            r.adoptZoom(1); // Host discards movement while the native app starts.
        }
        const double previous = 1.05 + 8 * 0.04;
        near(*r.update(fingers(previous * 1.01), 160, 1, config).zoom, 1.01);
    });
    test("direct window swipes keep a stable cycle despite activation changing z-order", [] {
        pinch::WindowCycle cycle;
        require(cycle.next({1, 2, 3}, 1, 1) == 2, "first next window"); cycle.commit(2);
        require(cycle.next({2, 1, 3}, 2, 1) == 3, "cycle collapsed to last two windows"); cycle.commit(3);
        require(cycle.next({3, 2, 1}, 3, -1) == 2, "reverse window direction");
    });
    test("external window activation resets the direct swipe order", [] {
        pinch::WindowCycle cycle;
        cycle.next({1, 2, 3}, 1, 1); cycle.commit(2);
        require(cycle.next({3, 1, 2}, 3, 1) == 1, "external activation ignored");
    });
    test("closed windows are removed from the direct swipe cycle", [] {
        pinch::WindowCycle cycle;
        cycle.next({1, 2, 3}, 1, 1); cycle.commit(2);
        require(cycle.next({2, 1}, 2, 1) == 1, "closed window remained selectable"); cycle.commit(1);
        require(cycle.next({1}, 1, 1) == 0, "single window should not be switched");
    });
    test("rejected foreground activation preserves the pending window candidate", [] {
        pinch::WindowCycle cycle;
        require(cycle.next({1, 2, 3}, 1, 1) == 2, "initial candidate");
        require(cycle.next({1, 3, 2}, 1, 1) == 2, "failure advanced cycle or reordered it");
        cycle.commit(2);
        require(cycle.next({2, 1, 3}, 2, 1) == 3, "confirmed switch resumes full cycle");
    });
    test("swipe direction separates vertical multitasking from direct lateral switching", [] {
        require(pinch::swipeDirection({-4, 0.5}) == -1, "left direction");
        require(pinch::swipeDirection({4, 0.5}) == 1, "right direction");
        require(pinch::swipeDirection({0.5, -4}) == -2, "up was interpreted as lateral");
        require(pinch::swipeDirection({0.5, 4}) == 2, "down was interpreted as lateral");
    });
    test("invalid three-finger frames cannot reuse a previous swipe direction", [] {
        pinch::Recognizer r;
        r.update(fingers(), 0, 1, config);
        r.update(fingers(1, 5), 16, 1, config);
        require(pinch::swipeDirection(r.movement()) == 1, "initial horizontal swipe not detected");
        auto palm = fingers();
        palm[0].confident = false;
        require(r.update(palm, 32, 1, config).phase == pinch::Phase::Idle, "palm not discarded");
        require(pinch::swipeDirection(r.movement()) == 0, "palm inherited a horizontal switch");

        r.update(fingers(), 48, 1, config);
        r.update(fingers(1, 1), 64, 1, config);
        require(r.update(fingers(3), 80, 1, config).phase == pinch::Phase::Rejected, "jump not rejected");
        require(pinch::swipeDirection(r.movement()) == 0, "rejected frame published a direction");
    });
    test("wheel retains high resolution deltas proportionally", [] {
        pinch::WheelMotion a, b;
        a.add(120, 2, 15, 16);
        for (int i = 0; i < 120; ++i) b.add(1, 2, 15, 16);
        near(a.goal(), b.goal()); near(a.goal(), 2.3);
    });
    test("wheel starts immediately and settles to the exact goal in 32 ms", [] {
        pinch::WheelMotion wheel;
        wheel.add(120, 1, 20, 16);
        const auto first = wheel.sample(100, 4);
        require(first && *first > 1 && *first < 1.2, "first frame did not interpolate");
        wheel.submitted(*first);
        const auto second = wheel.sample(116, 4);
        require(second && *second > *first && *second < 1.2, "intermediate frame did not advance smoothly");
        wheel.submitted(*second);
        const auto last = wheel.sample(132, 4);
        require(last.has_value(), "animation ended before its target");
        near(*last, 1.2);
        wheel.submitted(*last);
        require(!wheel.active() && !wheel.sample(140), "settled wheel still has a pending update");
    });
    test("whole notches preserve the logarithmic response and both configured bounds", [] {
        for (int step = 1; step <= 100; ++step) {
            for (double maximum : {1.0, 1.5, 4.0, 16.0, 4096.0}) {
                const double cap = std::clamp(maximum, 1.0, 16.0);
                for (double base : {1.0, 1.001, 1.95, 4.0, 12.35, 16.0}) {
                    for (int delta : {-120, 120}) {
                        const auto logarithm = std::log(std::min(base, cap)) + delta / 120.0 * std::log1p(step / 100.0);
                        const auto expected = std::clamp(std::exp(logarithm), 1.0, cap);
                        const auto actual = pinch::wheelZoomLevel(base, delta, step, maximum);
                        near(actual, expected, 1e-12);
                        require(actual >= 1 && actual <= cap, "whole notch exceeded a zoom bound");
                    }
                }
            }
        }
    });
    test("a faster display starts with a smaller step and keeps the same target", [] {
        pinch::WheelMotion fast, slow;
        fast.add(120, 2, 20, 16);
        slow.add(120, 2, 20, 16);
        require(*fast.sample(100, 4) < *slow.sample(100, 16), "initial sample ignored the display cadence");
        near(*fast.sample(132, 4), *slow.sample(132, 16));
    });
    test("successive wheel notches accumulate from their goal", [] {
        pinch::WheelMotion wheel;
        wheel.add(120, 2, 15, 16);
        wheel.submitted(*wheel.sample(100));
        wheel.add(240, 2.1, 15, 16);
        near(wheel.goal(), 2 * std::pow(1.15, 3));
    });
    test("wheel reversal starts from the latest submitted level", [] {
        pinch::WheelMotion wheel;
        wheel.add(120, 2, 15, 16);
        const auto mid = wheel.sample(100);
        wheel.submitted(*mid);
        wheel.add(-120, 2, 15, 16);
        const auto reversed = wheel.sample(101);
        require(reversed && *reversed < *mid && *reversed > 2, "reversal continued in the old direction");
        near(*wheel.sample(133), 2);
    });
    test("wheel limit does not accumulate invisible momentum", [] {
        pinch::WheelMotion wheel;
        wheel.add(32767, 15, 100, 16);
        near(wheel.goal(), 16);
        wheel.submitted(wheel.goal());
        wheel.add(-1, 16, 15, 16);
        require(*wheel.sample(100) < 16, "cannot leave upper limit immediately");
        wheel.add(-32768, 1, 100, 16);
        near(wheel.goal(), 1);
        wheel.submitted(wheel.goal());
        wheel.add(1, 1, 15, 16);
        require(*wheel.sample(200) > 1, "cannot leave lower limit");
    });
    test("wheel cancellation cannot replay the old goal", [] {
        pinch::WheelMotion wheel;
        wheel.add(120, 2, 15, 16);
        wheel.submitted(*wheel.sample(100));
        wheel.cancel();
        require(!wheel.sample(105), "cancelled target still pending");
        wheel.add(-120, 5, 15, 16);
        near(wheel.goal(), 5 / 1.15);
    });
    test("wheel negative and fractional movement share the same scale", [] {
        pinch::WheelMotion w; w.add(-60, 2, 15, 16);
        near(w.goal(), 2 / std::sqrt(1.15));
        w.add(0, 2, 15, 16); require(std::isfinite(w.goal()), "invalid wheel goal");
    });
    test("interactive session stays inactive across lock suspend resume", [] {
        pinch::InteractiveSession session; require(!session.active(), "unknown session must not accept zoom input");
        session.snapshot(true, true); require(session.active(), "unlocked session stays inactive");
        session.lock(); session.suspend(); session.resume();
        require(!session.active(), "resume accidentally unlocked a locked session");
        session.snapshot(true, false); require(!session.active(), "locked session snapshot accepted input");
        session.unlock(); require(session.active(), "unlock cannot recover input");
    });
    test("a connection is not an unlock", [] {
        pinch::InteractiveSession session; session.snapshot(true, true); session.lock();
        session.disconnect(); session.connect(); require(!session.active(), "reconnect bypasses lock");
        session.unlock(); require(session.active(), "unlocked reconnect stays inactive");
        session.disconnect(); require(!session.active(), "disconnected session keeps zoom active");
    });
    test("native launch has bounded retries with a cooldown", [] {
        pinch::NativeLaunchPolicy launch;
        require(launch.mayLaunch(0), "fresh login does not prewarm Magnifier");
        launch.attempted(0); require(!launch.mayLaunch(1), "zero uptime bypasses launch cooldown");
        require(launch.mayLaunch(1500), "cooldown never recovers"); launch.attempted(1500);
        launch.attempted(3000); require(!launch.mayLaunch(9000), "failed launch retries forever");
        launch.request(); require(launch.mayLaunch(9000), "fresh physical input cannot retry after temporary startup failure");
    });
    test("Win Esc prevents automatic reopen until fresh physical input", [] {
        pinch::NativeLaunchPolicy launch; launch.observe(true, true);
        require(launch.observe(false, false), "native exit not detected");
        require(!launch.mayLaunch(9000), "closed Magnifier reopens from the timer");
        launch.resetAttempts(); require(!launch.mayLaunch(10000), "resume or settings reopened closed Magnifier");
        launch.request(); require(launch.mayLaunch(10000), "fresh pinch cannot reopen Magnifier");
    });
    test("fresh wheel or pinch input preserves the last launch cooldown", [] {
        pinch::NativeLaunchPolicy launch;
        launch.attempted(6000);
        launch.request();
        require(!launch.mayLaunch(6001), "fresh input bypassed the failed launch cooldown");
        launch.request();
        require(!launch.mayLaunch(7499), "an input burst bypassed the launch cooldown");
        require(launch.mayLaunch(7500), "fresh input postponed the retry past its deadline");
    });
    test("an intentional close can be reopened immediately by fresh input", [] {
        pinch::NativeLaunchPolicy launch;
        launch.attempted(6000);
        launch.observe(true, true);
        require(launch.observe(false, false), "close of a working Magnifier not observed");
        require(!launch.mayLaunch(6050), "close reopened Magnifier automatically");
        launch.request();
        require(launch.mayLaunch(6050), "a deliberate reopen was throttled as a failure");
    });
    test("renderer rebuild is not a native process exit", [] {
        pinch::NativeLaunchPolicy launch; launch.observe(true, true);
        require(!launch.observe(false, true), "rebuilding renderer treated as an exit");
        launch.observe(true, true);
        require(launch.observe(false, false), "exit lost after renderer recovery");
    });
    test("clean close before native READY does not reopen from startup retries", [] {
        pinch::NativeLaunchPolicy launch; launch.attempted(100);
        launch.observe(false, true);
        require(launch.observe(false, false, true), "early clean close not detected");
        require(!launch.mayLaunch(9000), "Win Esc before READY still causes startup retries");
        launch.request(); require(launch.mayLaunch(9000), "fresh physical input cannot recover after early close");
    });
    test("live symbols are allowed across supported Windows 10 and 11 build families", [] {
        for (const std::uint32_t build : {19041u, 19045u, 22000u, 22621u, 22631u, 26100u, 26200u, 26300u, 27800u}) {
            require(compatibility::symbolAbiVerifiedOn(build), "supported Windows build rejected");
        }
        require(!compatibility::symbolAbiVerifiedOn(18363) && !compatibility::symbolAbiVerifiedOn(26200, 9) &&
                !compatibility::symbolAbiVerifiedOn(30000, 11),
                "unsupported OS version unexpectedly accepted");
    });
    test("missing optional native symbols preserve the continuous core", [] {
        constexpr auto all = (1u << 12) - 1;
        for (unsigned index : {6, 7, 8, 9}) {
            const auto plan = compatibility::nativePlan(all & ~compatibility::symbol(index));
            require(plan.supported && (plan.capabilities & compatibility::NativeCore), "optional native symbol disabled the entire backend");
        }
        require(!(compatibility::nativePlan(all & ~compatibility::symbol(7)).capabilities & compatibility::NativePointerGuard),
                "missing pointer stabilization falls back to native pointer tracking");
        require(compatibility::nativePlan(all & ~compatibility::symbol(4)).supported, "window bootstrap cannot replace absent Run");
        require(!(compatibility::nativePlan(all & ~compatibility::symbol(10)).capabilities & compatibility::NativeBootstrapWindows),
                "one WndProc cannot enable a half bootstrap group");
    });
    test("missing required native symbols preserve Windows instead of installing partial hooks", [] {
        constexpr auto all = (1u << 12) - 1;
        for (unsigned index : {0, 1, 2, 3, 5}) require(!compatibility::nativePlan(all & ~compatibility::symbol(index)).supported,
            "missing native core still allowed unsafe private calls");
        const auto uiOnly = compatibility::nativePlan(all & ~compatibility::symbol(4) & ~compatibility::symbol(11));
        require(uiOnly.supported && (uiOnly.capabilities & compatibility::NativeCore) &&
                (uiOnly.capabilities & compatibility::NativeBootstrapUiOnly) &&
                !(uiOnly.capabilities & compatibility::NativeBootstrapWindows),
                "a verified UI bootstrap must work without the renderer-window recovery helper");
        require(!compatibility::nativePlan(all & ~compatibility::symbol(4) & ~compatibility::symbol(10)).supported,
                "a renderer window alone cannot supply the Magnifier UI owner");
    });
    test("optional view signals do not disable touchpad gesture suppression", [] {
        for (unsigned index : {4, 5}) {
            const auto plan = compatibility::gatePlan(63 & ~compatibility::symbol(index), true);
            require(plan.supported && (plan.capabilities & compatibility::GateSwipe) && !(plan.capabilities & compatibility::GateVisibility),
                    "one missing visibility signal disables the whole gesture gate");
        }
        for (unsigned index : {0, 1, 2, 3}) {
            const auto incompleteSwipe = 63 & ~compatibility::symbol(index);
            const auto observer = compatibility::gatePlan(incompleteSwipe, true);
            require(observer.supported && (observer.capabilities & compatibility::GateVisibility) &&
                    !(observer.capabilities & compatibility::GateSwipe),
                    "an incomplete gesture group must leave Task View observation available and native gestures untouched");
            require(!compatibility::gatePlan(incompleteSwipe & ~compatibility::symbol(4), true).supported,
                    "desktop telemetry alone cannot replace either complete capability group");
        }
        require(!compatibility::overviewAllowed(0, compatibility::GateVisibility) &&
                !compatibility::overviewAllowed(compatibility::NativeViewportRestore, compatibility::GateSwipe),
                "overview cannot restore level and position with an incomplete capability set");
    });
    test("zoom wheel mailbox preserves fractional deltas and signed movement", [] {
        std::uint64_t packet = 0;
        for (int i = 0; i < 10000; ++i) packet = pinch::mergeZoomWheel(packet, 1, 7);
        require(pinch::wheelDelta(packet) == 10000 && pinch::wheelRevision(packet) == 7, "wheel units were discarded");
        packet = pinch::mergeZoomWheel(packet, -1500, 7);
        require(pinch::wheelDelta(packet) == 8500, "net movement was not proportional");
        packet = pinch::mergeZoomWheel(packet, 30, 8);
        require(pinch::wheelDelta(packet) == 30 && pinch::wheelRevision(packet) == 8, "revision mixed stale input");
    });
    test("zoom wheel's integer extrema saturate without wrapping", [] {
        constexpr int maximum = std::numeric_limits<int>::max();
        constexpr int minimum = std::numeric_limits<int>::min();
        auto packet = pinch::mergeZoomWheel(pinch::wheelPacket(maximum, 3), 32767, 3);
        require(pinch::wheelDelta(packet) == maximum, "positive packet overflow");
        packet = pinch::mergeZoomWheel(pinch::wheelPacket(minimum, 4), -32768, 4);
        require(pinch::wheelDelta(packet) == minimum, "negative packet overflow");
    });
    test("window switching still keeps only recent directional notches", [] {
        auto packet = pinch::mergeWheel(0, 32767, 7);
        require(pinch::wheelDelta(packet) == pinch::kWindowWheelPacketLimit, "unbounded window queue");
        packet = pinch::mergeWheel(packet, -1, 7);
        require(pinch::wheelDelta(packet) == -1, "window reversal retained old direction");
    });
    test("free spinning retains its full gain with a short final transition", [] {
        pinch::WheelMotion wheel;
        wheel.add(1800, 1, 15, 16);
        const auto first = wheel.sample(100);
        require(first && *first > 1 && *first < wheel.goal(), "free-spin first frame was flat or jumped to the end");
        wheel.submitted(*first);
        const auto last = wheel.sample(132);
        near(*last, std::pow(1.15, 15));
        wheel.submitted(*last);
        require(!wheel.sample(133), "free spin kept moving after the final frame");
        wheel.add(-1, 1, 15, 16);
        near(wheel.goal(), std::pow(1.15, 15 - 1.0 / 120));
    });
    test("coalesced and fine deltas give the same configured movement away from zoom bounds", [] {
        pinch::WheelMotion coalesced, fine, notch;
        coalesced.add(300, 1.25, 20, 16);
        for (int i = 0; i < 300; ++i) {
            fine.add(1, 1.25, 20, 16);
            fine.submitted(fine.goal());
        }
        notch.add(120, 1.25, 20, 16);
        near(notch.goal(), 1.5);
        near(coalesced.goal(), fine.goal());
        near(coalesced.goal(), 1.25 * std::pow(1.20, 2.5));
    });
    test("WindowCycle wraps arbitrarily large negative steps safely", [] {
        pinch::WindowCycle cycle;
        const std::vector<std::uintptr_t> windows{10, 20};
        require(cycle.next(windows, 10, -3) == 20, "negative step larger than list size failed to wrap");
        require(cycle.next(windows, 10, -4) == 10, "even negative multiple failed to wrap");
    });
    std::cout << passed << " tests passed\n";
}
