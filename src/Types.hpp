#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "MathUtil.hpp"

// One player as seen in a single frame snapshot. All addresses are target-process VAs.
struct PlayerInfo {
    uintptr_t player = 0;
    uintptr_t character = 0;
    uintptr_t humanoid = 0;
    uintptr_t rootPart = 0;
    uintptr_t rootPrimitive = 0;
    uintptr_t team = 0;  // 0 = no team
    std::string name;
    Vec3 pos;  // HumanoidRootPart world position
    float health = 0.f;
    float maxHealth = 0.f;
    bool isLocal = false;
};

struct Snapshot {
    bool valid = false;
    std::string status;  // what is wrong, or "ok"

    uintptr_t dataModel = 0, workspace = 0, camera = 0, world = 0, lighting = 0;
    uintptr_t playersService = 0, localPlayer = 0;
    int64_t placeId = 0;

    float view[16] = {};
    bool viewOk = false;
    Vec2 viewport;  // game viewport in pixels (from VisualEngine, falls back to client rect)
    Vec3 cameraPos;

    std::vector<PlayerInfo> players;  // includes the local player (isLocal = true)
    int localIndex = -1;
    const PlayerInfo* Local() const { return localIndex >= 0 ? &players[static_cast<size_t>(localIndex)] : nullptr; }
};
