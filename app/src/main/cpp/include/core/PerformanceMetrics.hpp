#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace notepad {

struct MetricsSnapshot {
    double startupMs{0.0};
    double lastFrameMs{0.0};
    double avgFrameMs{0.0};
    double maxFrameMs{0.0};
    double lastInputLatencyMs{0.0};
    double rssMegabytes{0.0};
    uint64_t totalFrames{0};
    uint64_t drawCalls{0};
    uint64_t textCacheHits{0};
    uint64_t textCacheMisses{0};
    size_t textCacheEntries{0};
};

// Fixed-capacity rolling frame profiler with zero heap allocations on hot path.
class PerformanceMetrics {
public:
    PerformanceMetrics() noexcept = default;

    void markStartupComplete(double startupMs) noexcept;
    void recordInputTimestampUs(uint64_t timestampUs) noexcept;
    void recordFrame(double frameMs, uint64_t frameEndUs, uint64_t drawCalls) noexcept;
    void recordCacheStats(uint64_t hits, uint64_t misses, size_t entries) noexcept;
    void setRendererInfo(const char* name, bool accelerated, bool vsync) noexcept;
    void refreshMemoryUsage() noexcept;

    MetricsSnapshot snapshot() const noexcept;
    const char* rendererName() const noexcept { return rendererName_; }
    bool isAccelerated() const noexcept { return accelerated_; }
    bool isVsyncEnabled() const noexcept { return vsync_; }

    static uint64_t nowUs() noexcept;

private:
    static constexpr size_t kWindowSize = 60;

    std::array<double, kWindowSize> frameTimes_{};
    size_t writeIndex_{0};
    size_t sampleCount_{0};

    double startupMs_{0.0};
    double lastFrameMs_{0.0};
    double maxFrameMs_{0.0};
    double lastInputLatencyMs_{0.0};
    double rssMegabytes_{0.0};

    uint64_t pendingInputUs_{0};
    uint64_t totalFrames_{0};
    uint64_t lastDrawCalls_{0};
    uint64_t textCacheHits_{0};
    uint64_t textCacheMisses_{0};
    size_t textCacheEntries_{0};

    const char* rendererName_{"unknown"};
    bool accelerated_{false};
    bool vsync_{false};
};

} // namespace notepad
