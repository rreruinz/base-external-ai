#pragma once
// Pure aim helpers (no Windows dependency, unit-tested in tests/).
#include <cmath>
#include <vector>

#include "MathUtil.hpp"

// Index of the point closest to `center` whose distance is <= fovRadius (fovRadius <= 0 = unlimited).
// Returns -1 if none qualifies. `valid[i] == false` entries are skipped.
inline int PickClosestToCenter(const std::vector<Vec2>& pts, const std::vector<bool>& valid, Vec2 center,
                               float fovRadius) {
    int best = -1;
    float bestD = 1.0e30f;
    for (size_t i = 0; i < pts.size(); ++i) {
        if (i < valid.size() && !valid[i]) continue;
        const float dx = pts[i].x - center.x;
        const float dy = pts[i].y - center.y;
        const float d = std::sqrt(dx * dx + dy * dy);
        if (fovRadius > 0.f && d > fovRadius) continue;
        if (d < bestD) {
            bestD = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

// Turns a screen-space error into integer relative mouse movement, carrying the fractional
// remainder between frames so small corrections are not lost.
//   smooth >= 1 : 1 = snap in one step, larger = slower approach
//   sens        : mouse pixels per screen pixel. UNCALIBRATED - depends on the game's camera sensitivity.
struct MouseStepper {
    float accX = 0.f, accY = 0.f;
    void Reset() { accX = accY = 0.f; }
    void Step(Vec2 delta, float smooth, float sens, int& outDx, int& outDy) {
        const float s = smooth < 1.f ? 1.f : smooth;
        float fx = delta.x / s * sens + accX;
        float fy = delta.y / s * sens + accY;
        constexpr float kMax = 2000.f;
        if (fx > kMax) fx = kMax;
        if (fx < -kMax) fx = -kMax;
        if (fy > kMax) fy = kMax;
        if (fy < -kMax) fy = -kMax;
        outDx = static_cast<int>(std::trunc(fx));
        outDy = static_cast<int>(std::trunc(fy));
        accX = fx - static_cast<float>(outDx);
        accY = fy - static_cast<float>(outDy);
    }
};
