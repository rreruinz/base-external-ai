#pragma once
// All user-tweakable state. Plain data; the UI edits it, Features/overlay read it.
// Key fields hold Windows virtual-key codes (0 = unbound).

struct Settings {
    // Combat
    bool aimEnabled = false;
    int aimKey = 0x02;  // VK_RBUTTON
    float aimFov = 150.f;
    float aimSmooth = 6.f;
    float aimSens = 1.0f;  // UNCALIBRATED: tune per game camera sensitivity
    float aimMaxDist = 1000.f;
    int aimTarget = 0;  // 0 = head (approx), 1 = chest
    bool aimTeamCheck = true;
    bool aimDrawFov = true;

    // Visuals
    bool espEnabled = true;
    bool espBox = true;
    bool espName = true;
    bool espHealth = true;
    bool espDistance = true;
    bool espTracers = false;
    bool espTeamCheck = false;
    float espMaxDist = 2000.f;
    float espColor[3] = {0.30f, 0.55f, 1.00f};

    // World
    bool fovEnabled = false;
    float fovDegrees = 90.f;
    bool gravityEnabled = false;
    float gravity = 196.2f;
    bool brightnessEnabled = false;
    float brightness = 3.f;
    bool noFog = false;
    bool noShadows = false;

    // Misc
    bool speedEnabled = false;
    float speed = 32.f;
    bool jumpEnabled = false;
    float jumpPower = 80.f;
    bool infiniteJump = false;

    // Rage
    bool rageAim = false;
    int rageKey = 0x02;  // VK_RBUTTON
    bool fly = false;
    float flySpeed = 60.f;
    int teleportKey = 0;  // 0 = unbound

    // Settings
    int menuKey = 0x2D;  // VK_INSERT
    bool streamProof = false;  // exclude the overlay from screen capture / streaming
};
