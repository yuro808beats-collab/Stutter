#pragma once
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

// All host times describe the first sample of the incoming block.
struct HostTiming {
    bool playing = false, hasSamples = false, hasPpq = false;
    std::int64_t samples = 0;
    double ppq = 0, bpm = 0;
    int numerator = 0, denominator = 0;
};

// Storage is allocated only in prepare(), never on the audio thread in push().
// Caller serializes access; processBlock uses a non-blocking try-lock.
class CaptureBuffer {
public:
    enum Phase { idle, waiting, recording, ready, empty };
    void prepare(double rate) {
        sampleRate = std::clamp(rate, 1.0, 384000.0);
        size_t capacity = static_cast<size_t>(sampleRate * 60.0);
        left.resize(capacity); right.resize(capacity);
        phase = idle; frames = 0; origin = {}; continuous = false; musical = false;
    }
    void arm() { frames = 0; origin = {}; continuous = false; musical = false; phase = left.empty() ? empty : waiting; }
    void finish() { if (phase == waiting || phase == recording) phase = frames ? ready : empty; }
    void push(const float* l, const float* r, int n, HostTiming timing = {}) noexcept {
        if ((phase != waiting && phase != recording) || n <= 0 || !l || !r) return;
        if (phase == waiting) {
            float peak = 0.0f;
            for (int i = 0; i < n; ++i) peak = std::max(peak, std::max(std::abs(l[i]), std::abs(r[i])));
            if (peak < 0.004f) return;
            // Keep the entire triggering block, including its initial silence.
            // Thus its first sample (not the first peak) is the capture origin.
            origin = timing;
            continuous = timing.playing && timing.hasSamples;
            musical = continuous && timing.hasPpq && std::isfinite(timing.ppq)
                      && std::isfinite(timing.bpm) && timing.bpm > 0;
            phase = recording;
        } else if (continuous) {
            // A stop, seek, loop wrap or skipped audio block must not be joined
            // to a timed capture as if it were consecutive timeline audio.
            if (!timing.playing || !timing.hasSamples ||
                std::abs(double(timing.samples) - double(origin.samples) - double(frames)) > 1.0) {
                finish(); return;
            }
            if (musical && (!timing.hasPpq || !std::isfinite(timing.ppq) ||
                !std::isfinite(timing.bpm) || std::abs(timing.bpm-origin.bpm) > 0.001 ||
                std::abs(timing.ppq-(origin.ppq+double(frames)/sampleRate*origin.bpm/60.0)) > 0.01))
                musical = false; // no false beat address for a tempo-changing take
        }
        auto count = std::min(static_cast<size_t>(n), left.size() - frames);
        std::copy_n(l, count, left.data() + frames);
        std::copy_n(r, count, right.data() + frames);
        frames += count;
        if (frames == left.size()) finish();
    }
    Phase phase = idle;
    double sampleRate = 48000;
    size_t frames = 0;
    HostTiming origin;
    bool continuous = false, musical = false;
    std::vector<float> left, right;
};
