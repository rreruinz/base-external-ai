#include "Features.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

bool KeyDown(int vk) { return vk > 0 && (GetAsyncKeyState(vk) & 0x8000) != 0; }

namespace {

constexpr float kPi = 3.14159265358979f;

// Aim-point height above HumanoidRootPart centre, in studs. APPROXIMATE (R6/R15 differ slightly).
constexpr float kHeadOffset = 1.6f;
constexpr float kChestOffset = 0.5f;

bool SameTeam(const PlayerInfo& a, const PlayerInfo& b) { return a.team != 0 && a.team == b.team; }

void SendMouseMove(int dx, int dy) {
    if (dx == 0 && dy == 0) return;
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(INPUT));
}

}  // namespace

void Features::Update(const Process& proc, const OffsetTable& off, const Snapshot& snap, const Settings& cfg,
                      HWND gameWindow, bool menuOpen) {
    hasTarget_ = false;
    if (!snap.valid) {
        stepper_.Reset();
        return;
    }
    ApplyOverrides(proc, off, snap, cfg);

    const bool gameFocused = gameWindow && GetForegroundWindow() == gameWindow;
    if (!gameFocused || menuOpen) {
        stepper_.Reset();
        tpWasDown_ = KeyDown(cfg.teleportKey);  // avoid a stray edge when focus returns
        return;
    }

    if (cfg.rageAim && KeyDown(cfg.rageKey))
        RunAim(snap, cfg, true);
    else if (cfg.aimEnabled && KeyDown(cfg.aimKey))
        RunAim(snap, cfg, false);
    else
        stepper_.Reset();

    RunMovement(proc, off, snap, cfg);
}

void Features::ApplyOverrides(const Process& proc, const OffsetTable& off, const Snapshot& snap, const Settings& cfg) {
    const PlayerInfo* me = snap.Local();
    const uintptr_t hum = me ? me->humanoid : 0;

    auto addr = [](uintptr_t base, uint64_t offset) -> uintptr_t { return base ? base + static_cast<uintptr_t>(offset) : 0; };

    // Humanoid
    const uintptr_t walkAddr = addr(hum, off.Humanoid_Walkspeed);
    const uintptr_t walkChkAddr = addr(hum, off.Humanoid_WalkspeedCheck);
    if (cfg.speedEnabled) {
        walk_.Apply(proc, walkAddr, cfg.speed);
        walkCheck_.Apply(proc, walkChkAddr, cfg.speed);
    } else {
        walk_.Release(proc, walkAddr);
        walkCheck_.Release(proc, walkChkAddr);
    }

    const uintptr_t jpAddr = addr(hum, off.Humanoid_JumpPower);
    const uintptr_t ujpAddr = addr(hum, off.Humanoid_UseJumpPower);
    if (cfg.jumpEnabled) {
        jumpPower_.Apply(proc, jpAddr, cfg.jumpPower);
        useJumpPower_.Apply(proc, ujpAddr, static_cast<uint8_t>(1));
    } else {
        jumpPower_.Release(proc, jpAddr);
        useJumpPower_.Release(proc, ujpAddr);
    }

    // Camera / World / Lighting
    const uintptr_t fovAddr = addr(snap.camera, off.Camera_FieldOfView);
    if (cfg.fovEnabled) fov_.Apply(proc, fovAddr, cfg.fovDegrees * kPi / 180.f);
    else fov_.Release(proc, fovAddr);

    const uintptr_t gravAddr = addr(snap.world, off.World_Gravity);
    if (cfg.gravityEnabled) gravity_.Apply(proc, gravAddr, cfg.gravity);
    else gravity_.Release(proc, gravAddr);

    const uintptr_t brAddr = addr(snap.lighting, off.Lighting_Brightness);
    if (cfg.brightnessEnabled) brightness_.Apply(proc, brAddr, cfg.brightness);
    else brightness_.Release(proc, brAddr);

    const uintptr_t fogAddr = addr(snap.lighting, off.Lighting_FogEnd);
    if (cfg.noFog) fogEnd_.Apply(proc, fogAddr, 1.0e6f);
    else fogEnd_.Release(proc, fogAddr);

    const uintptr_t shAddr = addr(snap.lighting, off.Lighting_GlobalShadows);
    if (cfg.noShadows) shadows_.Apply(proc, shAddr, static_cast<uint8_t>(0));
    else shadows_.Release(proc, shAddr);
}

void Features::ReleaseAll(const Process& proc, const OffsetTable& off, const Snapshot& snap) {
    if (!snap.valid) return;
    Settings allOff;
    allOff.speedEnabled = allOff.jumpEnabled = allOff.fovEnabled = allOff.gravityEnabled = false;
    allOff.brightnessEnabled = allOff.noFog = allOff.noShadows = false;
    ApplyOverrides(proc, off, snap, allOff);
}

void Features::RunAim(const Snapshot& snap, const Settings& cfg, bool rage) {
    const PlayerInfo* me = snap.Local();
    if (!snap.viewOk || !me || me->rootPrimitive == 0) {
        stepper_.Reset();
        return;
    }
    const Vec2 center{snap.viewport.x * 0.5f, snap.viewport.y * 0.5f};
    const float yOff = cfg.aimTarget == 0 ? kHeadOffset : kChestOffset;

    std::vector<Vec2> pts;
    std::vector<bool> ok;
    pts.reserve(snap.players.size());
    for (const PlayerInfo& p : snap.players) {
        Vec2 sp{};
        bool good = !p.isLocal && p.rootPrimitive != 0 && p.health > 0.f;
        if (good && cfg.aimTeamCheck && SameTeam(p, *me)) good = false;
        if (good && Length(p.pos - me->pos) > cfg.aimMaxDist) good = false;
        if (good) good = WorldToScreen(snap.view, p.pos + Vec3{0.f, yOff, 0.f}, snap.viewport, sp);
        pts.push_back(sp);
        ok.push_back(good);
    }
    const int idx = PickClosestToCenter(pts, ok, center, rage ? 0.f : cfg.aimFov);
    if (idx < 0) {
        stepper_.Reset();
        return;
    }
    hasTarget_ = true;
    target_ = pts[static_cast<size_t>(idx)];
    int dx = 0, dy = 0;
    stepper_.Step({target_.x - center.x, target_.y - center.y}, rage ? 1.f : cfg.aimSmooth, cfg.aimSens, dx, dy);
    SendMouseMove(dx, dy);
}

void Features::RunMovement(const Process& proc, const OffsetTable& off, const Snapshot& snap, const Settings& cfg) {
    const PlayerInfo* me = snap.Local();
    if (!me) return;

    if (cfg.infiniteJump && me->humanoid && KeyDown(VK_SPACE))
        proc.Write<uint8_t>(me->humanoid + off.Humanoid_Jump, 1);

    if (cfg.fly && me->rootPrimitive && snap.viewOk) {
        const Vec3 look = CameraLook(snap.view);
        const Vec3 right = CameraRight(snap.view);
        Vec3 dir{};
        if (KeyDown('W')) dir = dir + look;
        if (KeyDown('S')) dir = dir - look;
        if (KeyDown('D')) dir = dir + right;
        if (KeyDown('A')) dir = dir - right;
        if (KeyDown(VK_SPACE)) dir = dir + Vec3{0.f, 1.f, 0.f};
        if (KeyDown(VK_LCONTROL)) dir = dir - Vec3{0.f, 1.f, 0.f};
        const Vec3 vel = Normalized(dir) * cfg.flySpeed;  // zero vector when no key = hover
        proc.Write<Vec3>(me->rootPrimitive + off.Primitive_AssemblyLinearVelocity, vel);
    }

    const bool tpDown = KeyDown(cfg.teleportKey);
    if (tpDown && !tpWasDown_ && me->rootPrimitive) {
        const PlayerInfo* best = nullptr;
        float bestD = 1.0e30f;
        for (const PlayerInfo& p : snap.players) {
            if (p.isLocal || p.rootPrimitive == 0 || p.health <= 0.f) continue;
            const float d = Length(p.pos - me->pos);
            if (d < bestD) {
                bestD = d;
                best = &p;
            }
        }
        if (best) {
            proc.Write<Vec3>(me->rootPrimitive + off.Primitive_Position, best->pos + Vec3{0.f, 3.f, 0.f});
            proc.Write<Vec3>(me->rootPrimitive + off.Primitive_AssemblyLinearVelocity, Vec3{});
        }
    }
    tpWasDown_ = tpDown;
}
