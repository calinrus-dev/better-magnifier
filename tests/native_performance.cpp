// Offline workloads use production input code; --live changes the native zoom level.
#define PINCH_ZOOM_STANDALONE
#define wmain diagnostic_main
#include "../mods/kde-pinch-zoom.wh.cpp"
#undef wmain
#include <charconv>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string_view>
#include "host_probe.hpp"

namespace {

constexpr unsigned kFrames = 256;
constexpr unsigned kBatch = 4096;
constexpr unsigned kWarmup = 24;
constexpr unsigned kSamples = 160;

LONGLONG counter() {
    LARGE_INTEGER tick{};
    QueryPerformanceCounter(&tick);
    return tick.QuadPart;
}

double percentile(const std::vector<double>& sorted, double fraction) {
    return sorted[static_cast<std::size_t>(std::ceil(fraction * sorted.size())) - 1];
}

struct Frame {
    std::array<pinch::Report, 3> reports;
    std::array<pinch::Contact, 3> contacts;
    bool lifted = false;
    int wheel = 0;
};

struct Trace {
    std::array<Frame, kFrames> frames;
    pinch::Config config;
};
Trace makeTrace(unsigned seed) {
    std::mt19937 rng(seed);
    Trace trace{};
    // Load settings at run time, as in the Explorer host. Literal settings
    // inside the timed loop would let the compiler precompute wheel gains.
    trace.config.wheelStep = std::array{20, 15, 25}[seed % 3];
    trace.config.maxZoom = seed % 2 ? 8 : 16;
    for (unsigned i = 0; i < trace.frames.size(); ++i) {
        auto& f = trace.frames[i];
        const unsigned phase = i % 64;
        f.lifted = phase == 63;
        const double radius = 15 + std::min(phase, 63 - phase) * 0.21;
        const double jitter = (static_cast<int>(rng() % 101) - 50) * 0.001;
        f.contacts = {{{11, {50 - radius, 31 + jitter}}, {22, {50, 29}}, {33, {50 + radius, 31 - jitter}}}};
        std::rotate(f.contacts.begin(), f.contacts.begin() + (rng() % 3), f.contacts.end());
        for (unsigned j = 0; j < f.contacts.size(); ++j) {
            f.contacts[j].down = !f.lifted;
            f.reports[j] = {j == 0 ? 3u : 0u, (i * 80) & 0xFFFFu, {f.contacts[j]}};
        }
        f.wheel = (i % 16 < 8 ? 1 : -1) * static_cast<int>(1 + rng() % 100);
    }
    return trace;
}

double assemble(const Trace& trace, unsigned offset) {
    pinch::FrameAssembler assembler;
    double sum = 0;
    for (unsigned i = 0; i < kBatch; ++i) {
        for (const auto& report : trace.frames[(i + offset) % kFrames].reports) {
            if (const auto frame = assembler.feed(report, i * 8)) {
                for (const auto& contact : frame->contacts) sum += contact.down ? contact.point.x * contact.id : 0;
            }
        }
    }
    return sum;
}

double recognize(const Trace& trace, unsigned offset) {
    pinch::Recognizer recognizer;
    double level = 2, sum = 0;
    for (unsigned i = 0; i < kBatch; ++i) {
        const auto& contacts = trace.frames[(i + offset) % kFrames].contacts;
        const auto decision = recognizer.update(contacts, i * 8, level, trace.config, 8);
        level = decision.zoom.value_or(level);
        sum += level + decision.radius + static_cast<int>(decision.phase);
    }
    return sum;
}

template<bool FullNotches>
double wheel(const Trace& trace, unsigned offset) {
    pinch::WheelMotion motion;
    double level = 2, sum = 0;
    for (unsigned i = 0; i < kBatch; ++i) {
        const int units = trace.frames[(i + offset) % kFrames].wheel;
        motion.add(FullNotches ? (units > 0 ? 120 : -120) : units, level, trace.config.wheelStep, trace.config.maxZoom);
        if (const auto sample = motion.sample(i * 8, 8)) {
            level = *sample;
            motion.submitted(level);
        }
        // These are also the units used by the production IPC renderer.
        sum += std::llround(level * 10000) + std::llround(motion.goal() * 10000);
    }
    return sum;
}

using Workload = double(*)(const Trace&, unsigned);
void measure(const char* name, Workload run, const Trace& trace, LONGLONG frequency, bool raw) {
    std::vector<double> samples;
    samples.reserve(kSamples);
    double checksum = 0;
    for (unsigned i = 0; i < kWarmup + kSamples; ++i) {
        const auto start = counter();
        // Rotating the trace and consuming each result keeps real inputs and outputs observable.
        checksum += run(trace, i * 19);
        const auto elapsed = counter() - start;
        if (i >= kWarmup) samples.push_back(static_cast<double>(elapsed) * 1.0e9 / frequency / kBatch);
    }
    const double mean = std::accumulate(samples.begin(), samples.end(), 0.0) / samples.size();
    std::cout << "{\"name\":\"" << name << "\",\"checksum\":" << checksum << ",\"operationsPerSecond\":" << 1.0e9 / mean;
    if (raw) {
        std::cout << ",\"batchNsPerOp\":[";
        for (std::size_t i = 0; i < samples.size(); ++i) std::cout << (i ? "," : "") << samples[i];
        std::cout << ']';
    }
    std::sort(samples.begin(), samples.end());
    std::cout << ",\"p50NsPerOp\":" << percentile(samples, .50) << ",\"p95NsPerOp\":" << percentile(samples, .95)
              << ",\"p99NsPerOp\":" << percentile(samples, .99) << '}';
}

int offline(unsigned seed, bool raw, LONGLONG frequency) {
    DWORD_PTR allowed = 0, system = 0, pinned = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system) && allowed) {
        const DWORD_PTR first = allowed & (~allowed + 1);
        if (SetThreadAffinityMask(GetCurrentThread(), first)) pinned = first;
    }
    const auto trace = makeTrace(seed);
    std::cout << "{\"schemaVersion\":1,\"mode\":\"offline\",\"seed\":" << seed << ",\"qpcHz\":" << frequency
              << ",\"threadAffinityMask\":" << pinned << ",\"wheelStep\":" << trace.config.wheelStep << ",\"maxZoom\":" << trace.config.maxZoom
              << ",\"framesInTrace\":" << kFrames << ",\"operationsPerBatch\":" << kBatch
              << ",\"warmupBatches\":" << kWarmup << ",\"timedBatches\":" << kSamples << ",\"hotPaths\":[";
    measure("hybridHidFrame", assemble, trace, frequency, raw);
    std::cout << ',';
    measure("threeFingerRecognition", recognize, trace, frequency, raw);
    std::cout << ',';
    measure("highResolutionWheel", wheel<false>, trace, frequency, raw);
    std::cout << ',';
    measure("fullNotchWheel", wheel<true>, trace, frequency, raw);
    std::cout << "]}\n";
    return 0;
}

struct LiveEpoch {
    LONG shellPid, magnifierPid, inputRevision, zoomRevision, nativeCommands, shellRevision, viewMode, wheelEvents;
    LONG64 hostWindow;
    explicit LiveEpoch(const bridge::Record& r)
        : shellPid(r.shellPid), magnifierPid(r.magnifierPid), inputRevision(r.inputRevision),
          zoomRevision(r.zoomRevision), nativeCommands(r.nativeCommands), shellRevision(r.shellRevision),
          viewMode(r.nativeViewMode), wheelEvents(r.wheelEvents), hostWindow(r.hostWindow) {}
    const char* changed(const bridge::Record& r, LONG expectedSequence) const {
        if (r.shellPid != shellPid || r.magnifierPid != magnifierPid || r.hostWindow != hostWindow) return "hostChanged";
        if (!r.enabled || !r.controlEnabled || !r.gateReady || !r.magnifierReady) return "sessionOrBackendInactive";
        if (r.nativeViewMode != viewMode || r.shellRevision != shellRevision || r.shellMask || r.overviewSavedLevel) return "viewChanged";
        if (r.inputRevision != inputRevision || r.nativeCommands != nativeCommands) return "inputOrCommandChanged";
        if (r.wheelEvents != wheelEvents || r.wheelActive || r.down || r.pendingCommand) return "otherInput";
        if (r.requestWriting || r.requestedSequence != expectedSequence) return "requestReplaced";
        return nullptr;
    }
};

enum class Transfer { Applied, Timeout, Interrupted, NotSubmitted };
template<class Mapping>
struct LiveRun {
    Mapping& mapping;
    LiveEpoch epoch;
    LONG sequence;
    double initial, lastTarget;
    const char* interrupted = nullptr;
    unsigned stimuli = 0;
    bool awaitingPrime = false;

    bool valid() {
        auto& r = *mapping.get();
        interrupted = epoch.changed(r, sequence);
        if (!interrupted && !bridge::heartbeatFresh(r)) interrupted = "hostHeartbeatLost";
        const double level = mapping.nativeLevel();
        const LONG observedRevision = r.zoomRevision;
        if (!interrupted && observedRevision != epoch.zoomRevision) {
            // The first managed target can prime Magnifier. The native adapter
            // publishes the source and level, advances zoomRevision, then ACKs.
            const LONG pinch = static_cast<LONG>(bridge::InputSource::Pinch);
            const bool ownPrime = awaitingPrime && observedRevision == static_cast<LONG>(static_cast<DWORD>(epoch.zoomRevision) + 1u) &&
                r.requestRevision == epoch.zoomRevision && r.requestInputRevision == epoch.inputRevision &&
                r.requestedLevel == std::llround(lastTarget * 10000) && r.requestSource == pinch && r.currentSource == pinch &&
                level > 1 && std::abs(level - lastTarget) <= .0101;
            if (!ownPrime) interrupted = "zoomRevisionChanged";
            else if (r.appliedSequence == sequence) {
                epoch.zoomRevision = observedRevision;
                awaitingPrime = false;
            }
        }
        if (!interrupted && (level < std::min(initial, lastTarget) - .011 || level > std::max(initial, lastTarget) + .011))
            interrupted = "unexpectedNativeLevel";
        return !interrupted;
    }
    Transfer submit(double target, unsigned timeoutMs, bool settle = false) {
        if (interrupted) return Transfer::Interrupted;
        if (!valid()) return Transfer::Interrupted;
        // A producer advancing the shared sequence before or after this send invalidates the run.
        const LONG expected = static_cast<LONG>(static_cast<DWORD>(sequence) + 1u);
        if (!mapping.requestLevel(target, epoch.zoomRevision)) return Transfer::NotSubmitted;
        if (mapping.get()->requestedSequence != expected) { interrupted = "requestReplaced"; return Transfer::Interrupted; }
        sequence = expected;
        if (!settle) { ++stimuli; lastTarget = target; }
        awaitingPrime = !settle && stimuli == 1 && target > 1;
        const auto start = GetTickCount64();
        do {
            if (!valid()) return Transfer::Interrupted;
            if (InterlockedCompareExchange(&mapping.get()->appliedSequence, 0, 0) == sequence &&
                (!settle || std::abs(mapping.nativeLevel() - target) < .005)) {
                if (!valid()) return Transfer::Interrupted; // Re-read the revision after acquiring the ACK.
                awaitingPrime = false;
                return Transfer::Applied;
            }
            Sleep(1);
        } while (GetTickCount64() - start < timeoutMs);
        return Transfer::Timeout;
    }
};

int testLiveGuards() {
    struct FakeMapping {
        bridge::Record state{};
        int writes = 0;
        bool acknowledge = false, nativePrime = false;
        bridge::Record* get() { return &state; }
        double nativeLevel() const { return state.nativeLevel / 10000.0; }
        bool requestLevel(double level, LONG revision) {
            ++writes;
            state.requestedLevel = static_cast<LONG>(std::llround(level * 10000));
            state.requestRevision = revision;
            state.requestInputRevision = state.inputRevision;
            state.requestSource = static_cast<LONG>(bridge::InputSource::Pinch);
            InterlockedIncrement(&state.requestedSequence);
            if (acknowledge) {
                state.currentSource = state.requestSource;
                if (nativePrime && state.nativeLevel == 10000 && level > 1) InterlockedIncrement(&state.zoomRevision);
                state.appliedSequence = state.requestedSequence;
                state.nativeLevel = static_cast<LONG>(std::llround(level * 10000));
            }
            return true;
        }
    } mapping;
    auto& r = mapping.state;
    r.enabled = 1; r.controlEnabled = 1; r.gateReady = 1; r.magnifierReady = 1;
    r.nativeViewMode = 2; r.nativeLevel = 10000; r.heartbeat = GetTickCount64();
    LiveRun run{mapping, LiveEpoch(r), r.requestedSequence, 1.0, 1.0};
    if (run.submit(1.05, 0) != Transfer::Timeout) return 1;
    mapping.acknowledge = true;
    if (run.submit(1, 0, true) != Transfer::Applied || mapping.writes != 2) return 1;
    const auto epoch = run.epoch;
    for (auto field : {&bridge::Record::shellPid, &bridge::Record::magnifierPid, &bridge::Record::inputRevision,
                       &bridge::Record::nativeCommands, &bridge::Record::nativeViewMode,
                       &bridge::Record::shellRevision, &bridge::Record::shellMask, &bridge::Record::overviewSavedLevel,
                       &bridge::Record::wheelEvents, &bridge::Record::requestedSequence, &bridge::Record::requestWriting}) {
        const LONG original = r.*field;
        r.*field = original + 1;
        if (!epoch.changed(r, run.sequence)) return 1;
        r.*field = original;
    }
    r.controlEnabled = 0;
    if (!epoch.changed(r, run.sequence)) return 1;
    r.controlEnabled = 1;
    ++mapping.writes; // A different producer takes ownership of the level.
    InterlockedIncrement(&r.requestedSequence);
    if (run.submit(1, 0, true) != Transfer::Interrupted || mapping.writes != 3) return 1;
    r.requestedSequence = run.sequence;
    if (run.submit(1, 0, true) != Transfer::Interrupted || mapping.writes != 3) return 1;
    mapping.nativePrime = true;
    LiveRun priming{mapping, LiveEpoch(r), r.requestedSequence, 1.0, 1.0};
    if (priming.submit(1.005, 3) != Transfer::Applied || priming.submit(1.01, 3) != Transfer::Applied ||
        priming.submit(1, 3, true) != Transfer::Applied) {
        std::cerr << "Own renderer prime interrupted the benchmark.\n"; return 1;
    }
    LiveRun external{mapping, LiveEpoch(r), r.requestedSequence, 1.0, 1.0};
    InterlockedIncrement(&r.zoomRevision);
    if (external.submit(1.005, 3) != Transfer::Interrupted || external.stimuli != 0) return 1;
    // Sample exactly between the native prime's revision publication and its ACK.
    LiveRun pending{mapping, LiveEpoch(r), r.requestedSequence, 1.0, 1.005};
    pending.awaitingPrime = true;
    r.requestRevision = r.zoomRevision; r.requestedLevel = 10050; r.nativeLevel = 10100;
    InterlockedIncrement(&r.requestedSequence); pending.sequence = r.requestedSequence;
    InterlockedIncrement(&r.zoomRevision);
    if (!pending.valid() || pending.epoch.zoomRevision == r.zoomRevision) return 1;
    r.appliedSequence = pending.sequence;
    if (!pending.valid() || pending.awaitingPrime || pending.epoch.zoomRevision != r.zoomRevision) return 1;
    InterlockedIncrement(&r.zoomRevision);
    if (pending.valid()) return 1; // The one legitimate revision must never mask another.
    std::cout << "Live benchmark guards passed with simulated IPC.\n";
    return 0;
}

int live(LONGLONG frequency) {
    bridge::Mapping mapping;
    if (!mapping.open() || !mapping.hostAvailable() || !mapping.magnifierAvailable() ||
        !(mapping.get()->nativeCaps & compatibility::NativeCore)) return 3;
    auto& r = *mapping.get();
    const double initial = mapping.nativeLevel();
    const double cap = std::clamp(r.maxZoomPercent / 100.0, 1.0, 16.0);
    const double excursion = (cap - initial >= initial - 1) ? std::min(0.20, cap - initial) : -std::min(0.20, initial - 1);
    LiveRun run{mapping, LiveEpoch(r), r.requestedSequence, initial, initial};
    if (r.nativeViewMode != 2 || r.requestedSequence != r.appliedSequence || !run.valid() ||
        initial < 1 || initial > cap || std::abs(excursion) < 0.01) return 3;

    std::vector<double> latency;
    latency.reserve(40);
    Transfer result = Transfer::Applied;
    for (unsigned i = 1; i <= 40; ++i) {
        const auto start = counter();
        result = run.submit(initial + excursion * i / 40, 150);
        if (result != Transfer::Applied) break;
        latency.push_back((counter() - start) * 1000.0 / frequency);
        Sleep(16);
    }
    // Never restore over a newer producer, different user command, view or session.
    // On an isolated timeout supersede only our still-current sequence, once.
    const char* restoration = "notNeeded";
    bool restored = false;
    if (run.stimuli && run.interrupted) restoration = "skippedAfterInterruption";
    else if (run.stimuli) {
        switch (run.submit(initial, 1500, true)) {
        case Transfer::Applied: restored = true; restoration = "confirmed"; break;
        case Transfer::Interrupted: restoration = "interrupted"; break;
        case Transfer::Timeout: restoration = "timeout"; break;
        case Transfer::NotSubmitted: restoration = "notSubmitted"; break;
        }
    }
    std::sort(latency.begin(), latency.end());
    std::cout << "{\"schemaVersion\":1,\"mode\":\"live\",\"submittedStimuli\":" << run.stimuli << ",\"updates\":" << latency.size()
              << ",\"timeouts\":" << (result == Transfer::Timeout) << ",\"submitFailures\":" << (result == Transfer::NotSubmitted)
              << ",\"initialLevel\":" << initial << ",\"interrupted\":" << (run.interrupted ? "true" : "false")
              << ",\"interruptionReason\":\"" << (run.interrupted ? run.interrupted : "") << "\""
              << ",\"restored\":" << (restored ? "true" : "false") << ",\"restoration\":\"" << restoration << "\"";
    if (!latency.empty()) {
        std::cout << ",\"handoffMedianMs\":" << percentile(latency, .50) << ",\"handoffP95Ms\":" << percentile(latency, .95)
                  << ",\"handoffP99Ms\":" << percentile(latency, .99) << ",\"handoffMaxMs\":" << latency.back();
    }
    std::cout << "}\n";
    return run.interrupted ? 4 : result != Transfer::Applied || !restored ? 1 : 0;
}
#include "typing_viewport.hpp"
#include "writing_observer.hpp"
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && std::wstring_view(argv[1]) == L"--observe-writing") return writing_observer::run();
    if (argc == 2 && std::wstring_view(argv[1]) == L"--probe") return host_probe::run();
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) return 1;
    std::cout << std::setprecision(17);
    if (argc == 2 || argc == 3) {
        const std::wstring_view mode(argv[1]);
        if (mode == L"--typing-live" || mode == L"--typing-manual")
            return typing_fixture::run(argc == 3 ? argv[2] : nullptr, frequency.QuadPart, mode == L"--typing-manual");
    }
    if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test")
        return writing_observer::selfTest() ? testLiveGuards() : 1;
    if (argc == 2 && std::wstring_view(argv[1]) == L"--live") return live(frequency.QuadPart);
    if (argc >= 2 && std::wstring_view(argv[1]) == L"--offline") {
        unsigned seed = 20261202;
        bool raw = false;
        for (int i = 2; i < argc; ++i) {
            if (std::wstring_view(argv[i]) == L"--raw") raw = true;
            else if (std::wstring_view(argv[i]) == L"--seed" && i + 1 < argc) {
                const std::wstring_view value(argv[++i]);
                std::string digits(value.begin(), value.end());
                const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), seed);
                if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) return 2;
            } else return 2;
        }
        return offline(seed, raw, frequency.QuadPart);
    }
    std::cerr << "Usage: native-performance --offline [--raw] [--seed N] | --probe | --observe-writing | --live | --typing-live [new-trace.csv] | --typing-manual [new-trace.csv] (live typing modes can change desktop zoom)\n";
    return 2;
}
