#pragma once
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Storage is allocated only in prepare(), never on the audio thread in push().
// Caller serializes access; the processor uses a non-blocking try-lock in processBlock.
class CaptureBuffer {
public:
    enum Phase { idle, waiting, recording, ready, empty };
    void prepare(double rate) {
        sampleRate = std::clamp(rate, 1.0, 384000.0);
        size_t capacity = static_cast<size_t>(sampleRate * 60.0);
        left.resize(capacity); right.resize(capacity); phase = idle; frames = 0;
    }
    void arm() { frames = 0; phase = left.empty() ? empty : waiting; }
    void finish() { if (phase == waiting || phase == recording) phase = frames ? ready : empty; }
    void push(const float* l, const float* r, int n) noexcept {
        if ((phase != waiting && phase != recording) || n <= 0 || !l || !r) return;
        if (phase == waiting) {
            float peak = 0.0f;
            for (int i = 0; i < n; ++i) peak = std::max(peak, std::max(std::abs(l[i]), std::abs(r[i])));
            if (peak < 0.004f) return;
            phase = recording;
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
    std::vector<float> left, right;
};
