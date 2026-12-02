// Native benchmark only. WM_NULL exercises the Explorer host's message queue
// without moving the pointer, changing zoom or sending keyboard input.
#pragma once

namespace host_probe {
inline int run() {
    bridge::Mapping mapping;
    if (!mapping.open(false) || !mapping.hostAvailable()) {
        std::fputs("Explorer zoom host is unavailable.\n", stderr);
        return 3;
    }
    auto* state = mapping.get();
    const auto window = reinterpret_cast<HWND>(InterlockedCompareExchange64(&state->hostWindow, 0, 0));
    DWORD pid = 0;
    wchar_t className[128]{};
    if (!GetWindowThreadProcessId(window, &pid) || pid != static_cast<DWORD>(state->shellPid) ||
        !GetClassNameW(window, className, ARRAYSIZE(className)) || std::wcscmp(className, runtime::kClassName) != 0) {
        std::fputs("Explorer zoom host changed during discovery.\n", stderr);
        return 3;
    }
    constexpr int warmup = 16, samples = 256;
    LARGE_INTEGER frequency{}, start{}, finish{};
    if (!QueryPerformanceFrequency(&frequency)) return 1;
    std::vector<double> elapsed;
    elapsed.reserve(samples);
    DWORD error = ERROR_SUCCESS;
    for (int i = -warmup; i < samples; ++i) {
        DWORD_PTR reply{};
        SetLastError(ERROR_SUCCESS);
        QueryPerformanceCounter(&start);
        const auto sent = SendMessageTimeoutW(window, WM_NULL, 0, 0,
            SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 100, &reply);
        if (!sent) { error = GetLastError(); break; }
        QueryPerformanceCounter(&finish);
        if (i >= 0) elapsed.push_back((finish.QuadPart - start.QuadPart) * 1.0e6 / frequency.QuadPart);
        Sleep(5); // Space requests outside the timed interval.
    }
    std::sort(elapsed.begin(), elapsed.end());
    const auto percentile = [&](double q) {
        return elapsed.empty() ? -1.0 : elapsed[static_cast<std::size_t>(std::ceil(q * elapsed.size())) - 1];
    };
    std::printf("{\"mode\":\"host-message-rtt\",\"samples\":%zu,\"expected\":%d,\"warmup\":%d,"
                "\"p50Us\":%.3f,\"p95Us\":%.3f,\"p99Us\":%.3f,\"maxUs\":%.3f,\"win32Error\":%lu}\n",
                elapsed.size(), samples, warmup, percentile(0.5), percentile(0.95), percentile(0.99), percentile(1), error);
    return elapsed.size() == samples ? 0 : 1;
}
}  // namespace host_probe
