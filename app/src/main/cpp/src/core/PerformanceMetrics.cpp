#include "core/PerformanceMetrics.hpp"

#include <chrono>
#include <cstdio>

#if defined(__linux__) || defined(__ANDROID__)
#include <unistd.h>
#endif

namespace notepad {

uint64_t PerformanceMetrics::nowUs() noexcept {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}

void PerformanceMetrics::markStartupComplete(double startupMs) noexcept {
    startupMs_ = startupMs;
}

void PerformanceMetrics::recordInputTimestampUs(uint64_t timestampUs) noexcept {
    if (pendingInputUs_ == 0 || timestampUs < pendingInputUs_) {
        pendingInputUs_ = timestampUs;
    }
}

void PerformanceMetrics::recordFrame(double frameMs, uint64_t frameEndUs, uint64_t drawCalls) noexcept {
    lastFrameMs_ = frameMs;
    lastDrawCalls_ = drawCalls;
    frameTimes_[writeIndex_] = frameMs;
    writeIndex_ = (writeIndex_ + 1) % kWindowSize;
    if (sampleCount_ < kWindowSize) {
        ++sampleCount_;
    }
    ++totalFrames_;

    if (frameMs > maxFrameMs_) {
        maxFrameMs_ = frameMs;
    }

    if (pendingInputUs_ != 0 && frameEndUs >= pendingInputUs_) {
        lastInputLatencyMs_ = static_cast<double>(frameEndUs - pendingInputUs_) / 1000.0;
        pendingInputUs_ = 0;
    }
}

void PerformanceMetrics::recordCacheStats(uint64_t hits, uint64_t misses, size_t entries) noexcept {
    textCacheHits_ = hits;
    textCacheMisses_ = misses;
    textCacheEntries_ = entries;
}

void PerformanceMetrics::setRendererInfo(const char* name, bool accelerated, bool vsync) noexcept {
    rendererName_ = (name && name[0] != '\0') ? name : "unknown";
    accelerated_ = accelerated;
    vsync_ = vsync;
}

void PerformanceMetrics::refreshMemoryUsage() noexcept {
#if defined(__linux__) || defined(__ANDROID__)
    FILE* f = std::fopen("/proc/self/statm", "r");
    if (!f) {
        return;
    }
    unsigned long sizePages = 0;
    unsigned long residentPages = 0;
    if (std::fscanf(f, "%lu %lu", &sizePages, &residentPages) == 2) {
        long pageSize = sysconf(_SC_PAGESIZE);
        if (pageSize > 0) {
            const double bytes = static_cast<double>(residentPages) * static_cast<double>(pageSize);
            rssMegabytes_ = bytes / (1024.0 * 1024.0);
        }
    }
    std::fclose(f);
#endif
}

MetricsSnapshot PerformanceMetrics::snapshot() const noexcept {
    MetricsSnapshot snap{};
    snap.startupMs = startupMs_;
    snap.lastFrameMs = lastFrameMs_;
    snap.maxFrameMs = maxFrameMs_;
    snap.lastInputLatencyMs = lastInputLatencyMs_;
    snap.rssMegabytes = rssMegabytes_;
    snap.totalFrames = totalFrames_;
    snap.drawCalls = lastDrawCalls_;
    snap.textCacheHits = textCacheHits_;
    snap.textCacheMisses = textCacheMisses_;
    snap.textCacheEntries = textCacheEntries_;

    if (sampleCount_ > 0) {
        double sum = 0.0;
        for (size_t i = 0; i < sampleCount_; ++i) {
            sum += frameTimes_[i];
        }
        snap.avgFrameMs = sum / static_cast<double>(sampleCount_);
    }
    return snap;
}

} // namespace notepad
