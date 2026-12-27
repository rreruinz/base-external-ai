#pragma once
#include <windows.h>

#include "AimMath.hpp"
#include "Game.hpp"
#include "Settings.hpp"

// Remembers the original value of a field the first time we overwrite it, and puts it back on
// release. Never restores into a stale address (character respawned / camera replaced).
template <class T>
struct Override {
    uintptr_t addr = 0;
    T original{};
    bool holds = false;

    void Apply(const Process& p, uintptr_t target, const T& value) {
        if (!target) return;
        if (holds && addr != target) holds = false;  // old object is gone; do not write into it
        if (!holds) {
            T cur{};
            if (!p.Read(target, cur)) return;
            original = cur;
            addr = target;
            holds = true;
        }
        p.Write(target, value);
    }
    void Release(const Process& p, uintptr_t currentTarget) {
        if (holds && currentTarget && addr == currentTarget) p.Write(addr, original);
        holds = false;
    }
};

class Features {
public:
    // Per-frame. `menuOpen` blocks input-driven features while the menu is being used.
    void Update(const Process& proc, const OffsetTable& off, const Snapshot& snap, const Settings& cfg,
                HWND gameWindow, bool menuOpen);
    // Restores every overridden value that is still reachable. Safe to call repeatedly.
    void ReleaseAll(const Process& proc, const OffsetTable& off, const Snapshot& snap);

    // For the UI: the aim point currently locked, if any (viewport pixels).
    bool HasAimTarget() const { return hasTarget_; }
    Vec2 AimTarget() const { return target_; }

private:
    void ApplyOverrides(const Process& proc, const OffsetTable& off, const Snapshot& snap, const Settings& cfg);
    void RunAim(const Snapshot& snap, const Settings& cfg, bool rage);
    void RunMovement(const Process& proc, const OffsetTable& off, const Snapshot& snap, const Settings& cfg);

    Override<float> walk_, walkCheck_, jumpPower_, fov_, gravity_, brightness_, fogEnd_;
    Override<uint8_t> useJumpPower_, shadows_;
    MouseStepper stepper_;
    bool hasTarget_ = false;
    Vec2 target_;
    bool tpWasDown_ = false;
};

// Key helpers
bool KeyDown(int vk);
