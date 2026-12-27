#pragma once
#include <windows.h>

#include <string>

#include "Offsets.hpp"
#include "Settings.hpp"
#include "Types.hpp"

struct ImDrawList;

struct UiContext {
    Settings& cfg;
    const Snapshot& snap;
    bool attached = false;
    std::string attachStatus;
    DWORD pid = 0;
    std::string versionFolder;
    const OffsetTable& offsets;
    const OffsetLoadReport& offsetReport;
    bool crossCheckOk = false;
    std::string stringInfo;
    std::string streamProofStatus;  // result of SetWindowDisplayAffinity
    bool unloadRequested = false;   // set by the Unload button
};

namespace Ui {
void ApplyTheme();
void PollKeyCapture();       // call once per frame before building the menu
bool IsCapturingKey();       // true while a keybind button waits for a key
void DrawMenu(UiContext& ctx, bool anchorTopLeft, bool resetPosition);
// Draws ESP + aim FOV on `dl`. `scale` converts game-viewport pixels to overlay pixels.
void DrawOverlay(ImDrawList* dl, const Snapshot& snap, const Settings& cfg, Vec2 scale, bool hasAimTarget,
                 Vec2 aimTarget);
constexpr float kMenuWidth = 760.f;
constexpr float kMenuHeight = 480.f;
}  // namespace Ui
