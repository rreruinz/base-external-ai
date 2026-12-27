// Isolated checks for the platform-independent logic. Build: see CMakeLists (non-Windows) or
//   g++ -std=c++20 -Isrc -DAZ_DUMP_PATH='"tests/dump_reference.txt"' tests/logic_tests.cpp src/Offsets.cpp
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "AimMath.hpp"
#include "MathUtil.hpp"
#include "OffsetParser.hpp"
#include "Offsets.hpp"

static int g_fail = 0, g_pass = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) ++g_pass;                                                      \
        else { ++g_fail; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static bool Near(float a, float b, float eps = 0.5f) { return std::fabs(a - b) <= eps; }

// ---- synthetic camera (right-handed, Y up, looks down -Z in view space) ---------------------------
struct Cam {
    float m[16];
    Vec3 look, right;
};
static Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static Cam MakeCam(Vec3 pos, float yawDeg, float pitchDeg, float vfovDeg, float aspect) {
    const float yaw = yawDeg * 3.14159265f / 180.f, pitch = pitchDeg * 3.14159265f / 180.f;
    Cam c;
    c.look = Normalized({std::sin(yaw) * std::cos(pitch) * -1.f, std::sin(pitch), -std::cos(yaw) * std::cos(pitch)});
    const Vec3 up0{0, 1, 0};
    c.right = Normalized(Cross(c.look, up0));
    const Vec3 up = Cross(c.right, c.look);
    // view rows: right, up, -look with translation
    float v[4][4] = {{c.right.x, c.right.y, c.right.z, -Dot(c.right, pos)},
                     {up.x, up.y, up.z, -Dot(up, pos)},
                     {-c.look.x, -c.look.y, -c.look.z, Dot(c.look, pos)},
                     {0, 0, 0, 1}};
    const float n = 0.1f, f = 10000.f;
    const float t = 1.f / std::tan(vfovDeg * 3.14159265f / 360.f);
    float p[4][4] = {{t / aspect, 0, 0, 0}, {0, t, 0, 0}, {0, 0, (f + n) / (n - f), 2 * f * n / (n - f)}, {0, 0, -1, 0}};
    for (int r = 0; r < 4; ++r)
        for (int k = 0; k < 4; ++k) {
            float s = 0;
            for (int j = 0; j < 4; ++j) s += p[r][j] * v[j][k];
            c.m[r * 4 + k] = s;
        }
    return c;
}

static void TestParser() {
    std::ifstream f(AZ_DUMP_PATH, std::ios::binary);
    CHECK(static_cast<bool>(f));
    std::stringstream ss;
    ss << f.rdbuf();
    const ParsedOffsets r = ParseOffsets(ss.str());
    CHECK(r.errors.empty());
    CHECK(r.values.size() > 300);
    std::printf("  dump entries parsed: %zu, errors: %zu\n", r.values.size(), r.errors.size());
    CHECK(r.values.at("Humanoid::Walkspeed") == 0x1c8);
    CHECK(r.values.at("FakeDataModel::Pointer") == 0x93ead30);
    CHECK(r.values.at("Instance::Name") == 0x0);

    // Every compiled-in default must equal the dump (catches transcription errors).
    int checked = 0, mismatched = 0;
#define AZ_X(C, F, V)                                                  \
    {                                                                  \
        auto it = r.values.find(#C "::" #F);                           \
        ++checked;                                                     \
        if (it == r.values.end() || it->second != static_cast<uint64_t>(V)) { \
            ++mismatched;                                              \
            std::printf("  MISMATCH %s::%s default=0x%llx dump=%s\n", #C, #F, (unsigned long long)(V), \
                        it == r.values.end() ? "missing" : std::to_string(it->second).c_str());       \
        }                                                              \
    }
    AZ_OFFSET_LIST(AZ_X)
#undef AZ_X
    std::printf("  defaults checked against dump: %d, mismatches: %d\n", checked, mismatched);
    CHECK(mismatched == 0);

    // Override path
    OffsetTable t;
    const ParsedOffsets o = ParseOffsets("Humanoid::Walkspeed = 0x2c8\nFoo::Bar = 5\nexpected_version = version-abc\n# c\n// c\n");
    std::vector<std::string> unknown;
    const int applied = ApplyParsed(t, o, &unknown);
    CHECK(applied == 1);
    CHECK(t.Humanoid_Walkspeed == 0x2c8);
    CHECK(t.Humanoid_Health == 0x184);  // untouched
    CHECK(t.expectedVersion == "version-abc");
    CHECK(unknown.size() == 1 && unknown[0] == "Foo::Bar");

    // Bad input
    const ParsedOffsets b = ParseOffsets("garbage\nA::B = zz\nA::C = 0x\nA::D = 0xFFFFFFFFFFFFFFFFF\nA::E = 12\n");
    CHECK(b.values.size() == 1 && b.values.at("A::E") == 12);
    CHECK(b.errors.size() == 4);
}

static void TestProjection() {
    const Vec2 vp{1920, 1080};
    Cam c = MakeCam({10, 5, -3}, 30.f, -10.f, 70.f, 1920.f / 1080.f);
    CHECK(ViewMatrixPlausible(c.m));
    Vec2 s{};
    // straight ahead -> screen centre
    CHECK(WorldToScreen(c.m, Vec3{10, 5, -3} + c.look * 50.f, vp, s));
    CHECK(Near(s.x, 960) && Near(s.y, 540));
    // right edge of horizontal FOV at distance 20
    const float hHalf = std::atan(std::tan(70.f * 3.14159265f / 360.f) * 1920.f / 1080.f);
    const Vec3 edge = Vec3{10, 5, -3} + c.look * 20.f + c.right * (20.f * std::tan(hHalf));
    CHECK(WorldToScreen(c.m, edge, vp, s));
    CHECK(Near(s.x, 1920, 1.0f) && Near(s.y, 540, 20.f));
    // above -> smaller y ; right -> bigger x
    CHECK(WorldToScreen(c.m, Vec3{10, 5, -3} + c.look * 20.f + Vec3{0, 3, 0}, vp, s));
    CHECK(s.y < 540);
    // behind camera rejected
    CHECK(!WorldToScreen(c.m, Vec3{10, 5, -3} - c.look * 20.f, vp, s));
    // extracted basis matches construction
    const Vec3 l = CameraLook(c.m), r = CameraRight(c.m);
    CHECK(Near(l.x, c.look.x, 0.01f) && Near(l.y, c.look.y, 0.01f) && Near(l.z, c.look.z, 0.01f));
    CHECK(Near(r.x, c.right.x, 0.01f) && Near(r.y, c.right.y, 0.01f) && Near(r.z, c.right.z, 0.01f));
    // transposed / garbage matrices are rejected
    float tr[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) tr[i * 4 + j] = c.m[j * 4 + i];
    CHECK(!ViewMatrixPlausible(tr));
    float zero[16] = {};
    CHECK(!ViewMatrixPlausible(zero));
    float nanm[16];
    for (int i = 0; i < 16; ++i) nanm[i] = c.m[i];
    nanm[3] = NAN;
    CHECK(!ViewMatrixPlausible(nanm));
    CHECK(!PlausiblePointer(0) && !PlausiblePointer(0xFFFF) && PlausiblePointer(0x7ff612340000ull) && !PlausiblePointer(0xFFFFFFFFFFFFFFFFull));
}

static void TestAim() {
    std::vector<Vec2> pts{{100, 100}, {960, 560}, {1000, 540}, {5000, 5000}};
    std::vector<bool> ok{true, true, true, true};
    const Vec2 center{960, 540};
    CHECK(PickClosestToCenter(pts, ok, center, 0.f) == 1);       // unlimited
    CHECK(PickClosestToCenter(pts, ok, center, 10.f) == -1);      // nothing within 10px
    CHECK(PickClosestToCenter(pts, ok, center, 30.f) == 1);
    ok[1] = false;
    CHECK(PickClosestToCenter(pts, ok, center, 100.f) == 2);      // skips invalid
    CHECK(PickClosestToCenter({}, {}, center, 0.f) == -1);

    MouseStepper st;
    int dx = 0, dy = 0;
    st.Step({100, -50}, 4.f, 1.f, dx, dy);
    CHECK(dx == 25 && dy == -12);
    st.Step({100, -50}, 4.f, 1.f, dx, dy);   // remainder carried: -12.5 + -0.5 = -13
    CHECK(dx == 25 && dy == -13);
    st.Reset();
    st.Step({0.3f, 0.3f}, 1.f, 1.f, dx, dy); // sub-pixel: no move, remainder kept
    CHECK(dx == 0 && dy == 0);
    st.Step({0.3f, 0.3f}, 1.f, 1.f, dx, dy);
    st.Step({0.3f, 0.3f}, 1.f, 1.f, dx, dy);
    st.Step({0.3f, 0.3f}, 1.f, 1.f, dx, dy); // 4*0.3 = 1.2 -> one pixel by now
    CHECK(dx == 1 && dy == 1);
    st.Reset();
    st.Step({1e9f, -1e9f}, 1.f, 1.f, dx, dy); // clamped
    CHECK(dx == 2000 && dy == -2000);
    st.Reset();
    st.Step({100, 0}, 0.f, 1.f, dx, dy);      // smooth < 1 treated as 1 (snap)
    CHECK(dx == 100);

    // Convergence: closed loop with the camera moving by exactly what we send (sens calibrated to 1).
    float err = 400.f;
    MouseStepper s2;
    for (int i = 0; i < 60; ++i) {
        int mx = 0, my = 0;
        s2.Step({err, 0}, 5.f, 1.f, mx, my);
        err -= static_cast<float>(mx);
    }
    CHECK(std::fabs(err) < 2.f);
}

int main() {
    TestParser();
    TestProjection();
    TestAim();
    std::printf("passed %d, failed %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
