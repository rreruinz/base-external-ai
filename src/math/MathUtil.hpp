#pragma once
// Pure math. Coordinate system: Roblox, Y up, right-handed, studs.
// ViewMatrix layout ASSUMED (verified only against a synthetic matrix in tests/):
//   16 floats, row-major, "view * projection". Row 3 (m[12..15]) gives clip.w,
//   so m[12..14] is the camera look direction, m[0..2] points right, m[4..6] points up.
#include <cmath>
#include <cstdint>

struct Vec2 {
    float x = 0.f, y = 0.f;
};

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }
inline Vec3 Normalized(const Vec3& a) {
    const float l = Length(a);
    return l > 1e-6f ? a * (1.f / l) : Vec3{};
}
inline bool IsFiniteF(float v) { return std::isfinite(v) && std::fabs(v) < 1.0e7f; }
inline bool IsFiniteV(const Vec3& v) { return IsFiniteF(v.x) && IsFiniteF(v.y) && IsFiniteF(v.z); }

// Projects a world point. Returns false for points behind the camera or non-finite results.
inline bool WorldToScreen(const float m[16], const Vec3& p, Vec2 viewport, Vec2& out) {
    const float w = m[12] * p.x + m[13] * p.y + m[14] * p.z + m[15];
    if (!(w > 0.001f)) return false;
    const float cx = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    const float cy = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    const float nx = cx / w;
    const float ny = cy / w;
    out.x = (viewport.x * 0.5f) * (nx + 1.f);
    out.y = (viewport.y * 0.5f) * (1.f - ny);
    return std::isfinite(out.x) && std::isfinite(out.y) && std::fabs(out.x) < 1.0e6f && std::fabs(out.y) < 1.0e6f;
}

inline Vec3 CameraLook(const float m[16]) { return Normalized({m[12], m[13], m[14]}); }
inline Vec3 CameraRight(const float m[16]) { return Normalized({m[0], m[1], m[2]}); }

// Plausibility check for a view matrix read from process memory.
// A real perspective view*proj has |row3.xyz| == 1 (unit look vector) and right . look == 0.
// A transposed or garbage matrix fails this.
inline bool ViewMatrixPlausible(const float m[16]) {
    for (int i = 0; i < 16; ++i)
        if (!IsFiniteF(m[i])) return false;
    const Vec3 look{m[12], m[13], m[14]};
    const float ll = Length(look);
    if (ll < 0.95f || ll > 1.05f) return false;
    const Vec3 right = Normalized({m[0], m[1], m[2]});
    if (Length(right) < 0.5f) return false;
    return std::fabs(Dot(right, Normalized(look))) < 0.05f;
}

// Heuristic: is this a plausible user-mode pointer on x64 Windows.
inline bool PlausiblePointer(uint64_t p) { return p >= 0x10000ull && p < 0x00007FFFFFFF0000ull; }
