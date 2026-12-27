#include "Ui.hpp"

#include <algorithm>
#include <cstdio>

#include "Features.hpp"  // KeyDown
#include "imgui.h"

namespace {

// ---- palette (dark blue) -------------------------------------------------------------------------
const ImVec4 kAccent(0.27f, 0.52f, 0.98f, 1.00f);
const ImVec4 kAccentDim(0.16f, 0.32f, 0.68f, 1.00f);
const ImVec4 kAccentHot(0.36f, 0.62f, 1.00f, 1.00f);
const ImVec4 kBgWindow(0.039f, 0.059f, 0.106f, 0.98f);
const ImVec4 kBgPanel(0.055f, 0.082f, 0.147f, 1.00f);
const ImVec4 kBgFrame(0.078f, 0.115f, 0.208f, 1.00f);
const ImVec4 kBgFrameHot(0.105f, 0.158f, 0.282f, 1.00f);
const ImVec4 kBorder(0.110f, 0.170f, 0.310f, 1.00f);
const ImVec4 kText(0.88f, 0.92f, 1.00f, 1.00f);
const ImVec4 kTextDim(0.45f, 0.53f, 0.70f, 1.00f);

enum class Tab { Combat, Visuals, Misc, World, Rage, Settings };

// ---- key capture ---------------------------------------------------------------------------------
int* g_captureTarget = nullptr;
bool g_waitRelease = false;

bool IsExtendedKey(int vk) {
    switch (vk) {
        case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_NUMLOCK: case VK_RCONTROL:
        case VK_RMENU: case VK_DIVIDE: case VK_SNAPSHOT:
            return true;
        default:
            return false;
    }
}

std::string KeyName(int vk) {
    switch (vk) {
        case 0: return "None";
        case VK_LBUTTON: return "Mouse 1";
        case VK_RBUTTON: return "Mouse 2";
        case VK_MBUTTON: return "Mouse 3";
        case VK_XBUTTON1: return "Mouse 4";
        case VK_XBUTTON2: return "Mouse 5";
        default: break;
    }
    UINT sc = MapVirtualKeyA(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    LONG lparam = static_cast<LONG>(sc << 16);
    if (IsExtendedKey(vk)) lparam |= (1 << 24);
    char buf[64] = {};
    if (sc && GetKeyNameTextA(lparam, buf, sizeof(buf)) > 0) return buf;
    char fb[16];
    std::snprintf(fb, sizeof(fb), "VK 0x%02X", vk);
    return fb;
}

void KeyBind(const char* label, int* vk) {
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SameLine(190.f);
    const bool waiting = (g_captureTarget == vk);
    const std::string text = waiting ? "press a key..." : KeyName(*vk);
    if (ImGui::Button(text.c_str(), ImVec2(150.f, 0.f))) {
        g_captureTarget = vk;
        g_waitRelease = true;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        *vk = 0;
        if (waiting) g_captureTarget = nullptr;
    }
    ImGui::PopID();
}

// ---- small widgets -------------------------------------------------------------------------------
void Section(const char* title) {
    ImGui::Spacing();
    ImGui::TextColored(kAccent, "%s", title);
    ImGui::Separator();
    ImGui::Spacing();
}

void Hint(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

bool TabButton(const char* label, bool active, ImVec2 size) {
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.12f, 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Button, active ? kBgFrameHot : ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kBgFrameHot);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kBgFrame);
    ImGui::PushStyleColor(ImGuiCol_Text, active ? kText : kTextDim);
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    if (active) {
        const ImVec2 a = ImGui::GetItemRectMin();
        const ImVec2 b = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddRectFilled(a, ImVec2(a.x + 3.f, b.y), ImGui::GetColorU32(kAccent), 2.f);
    }
    return clicked;
}

void SliderRow(const char* label, float* v, float lo, float hi, const char* fmt) {
    ImGui::SetNextItemWidth(260.f);
    ImGui::SliderFloat(label, v, lo, hi, fmt);
}

void StatusLine(const char* key, const std::string& value, bool good) {
    ImGui::TextColored(kTextDim, "%s", key);
    ImGui::SameLine(190.f);
    ImGui::TextColored(good ? ImVec4(0.45f, 0.85f, 0.60f, 1.f) : ImVec4(0.95f, 0.50f, 0.45f, 1.f), "%s", value.c_str());
}

// ---- tabs ----------------------------------------------------------------------------------------
void TabCombat(Settings& c) {
    Section("Aim assist");
    ImGui::Checkbox("Enabled##aim", &c.aimEnabled);
    KeyBind("Aim key", &c.aimKey);
    const char* targets[] = {"Head (approx.)", "Chest"};
    ImGui::SetNextItemWidth(260.f);
    ImGui::Combo("Target", &c.aimTarget, targets, 2);
    SliderRow("FOV", &c.aimFov, 10.f, 600.f, "%.0f px");
    SliderRow("Smoothing", &c.aimSmooth, 1.f, 30.f, "%.1f");
    SliderRow("Sensitivity", &c.aimSens, 0.1f, 5.f, "%.2f");
    SliderRow("Max distance", &c.aimMaxDist, 50.f, 3000.f, "%.0f studs");
    ImGui::Checkbox("Team check", &c.aimTeamCheck);
    ImGui::Checkbox("Draw FOV circle", &c.aimDrawFov);
    Hint("Sensitivity is uncalibrated: raise it if the aim undershoots, lower it if it oscillates.");
}

void TabVisuals(Settings& c) {
    Section("ESP");
    ImGui::Checkbox("Enabled##esp", &c.espEnabled);
    ImGui::Checkbox("Box", &c.espBox);
    ImGui::Checkbox("Name", &c.espName);
    ImGui::Checkbox("Health bar", &c.espHealth);
    ImGui::Checkbox("Distance", &c.espDistance);
    ImGui::Checkbox("Tracers", &c.espTracers);
    ImGui::Checkbox("Hide teammates", &c.espTeamCheck);
    SliderRow("Max distance", &c.espMaxDist, 50.f, 5000.f, "%.0f studs");
    ImGui::ColorEdit3("Color", c.espColor, ImGuiColorEditFlags_NoInputs);
}

void TabMisc(Settings& c) {
    Section("Movement");
    ImGui::Checkbox("Walk speed", &c.speedEnabled);
    SliderRow("##speed", &c.speed, 8.f, 200.f, "%.0f");
    ImGui::Checkbox("Jump power", &c.jumpEnabled);
    SliderRow("##jump", &c.jumpPower, 20.f, 300.f, "%.0f");
    ImGui::Checkbox("Infinite jump", &c.infiniteJump);
    Hint("Values are restored when a feature is switched off.");
}

void TabWorld(Settings& c) {
    Section("Camera");
    ImGui::Checkbox("Field of view", &c.fovEnabled);
    SliderRow("##fov", &c.fovDegrees, 30.f, 120.f, "%.0f deg");
    Section("Physics");
    ImGui::Checkbox("Gravity", &c.gravityEnabled);
    SliderRow("##grav", &c.gravity, 0.f, 400.f, "%.1f");
    Section("Lighting");
    ImGui::Checkbox("Brightness", &c.brightnessEnabled);
    SliderRow("##bright", &c.brightness, 0.f, 10.f, "%.1f");
    ImGui::Checkbox("Remove fog", &c.noFog);
    ImGui::Checkbox("Disable shadows", &c.noShadows);
}

void TabRage(Settings& c) {
    Section("Rage aim");
    ImGui::Checkbox("Enabled##rage", &c.rageAim);
    KeyBind("Rage key", &c.rageKey);
    Hint("Snaps instantly to the closest target on screen, no FOV limit. Uses the team check and distance from Combat.");
    Section("Fly");
    ImGui::Checkbox("Fly", &c.fly);
    SliderRow("Fly speed", &c.flySpeed, 10.f, 250.f, "%.0f");
    Hint("W/A/S/D move relative to the camera, Space up, Left Ctrl down. Hovers when idle.");
    Section("Teleport");
    KeyBind("Nearest player", &c.teleportKey);
}

void TabSettings(UiContext& ctx) {
    Settings& c = ctx.cfg;
    Section("Interface");
    KeyBind("Menu key", &c.menuKey);
    Hint("Left-click a bind to change it, right-click to clear, Esc cancels.");

    Section("Status");
    StatusLine("Roblox", ctx.attached ? ("attached, PID " + std::to_string(ctx.pid)) : ctx.attachStatus, ctx.attached);
    if (ctx.attached) {
        const bool pinned = !ctx.offsets.expectedVersion.empty();
        StatusLine("Build", ctx.versionFolder.empty() ? "unknown" : ctx.versionFolder, true);
        StatusLine("Offsets pinned", pinned ? "yes (" + ctx.offsets.expectedVersion + ")" : "no (see README)", pinned);
        StatusLine("Offsets file", ctx.offsetReport.fileFound ? ("offsets.txt, " + std::to_string(ctx.offsetReport.applied) + " applied") : "built-in defaults", true);
        StatusLine("Game state", ctx.snap.status, ctx.snap.valid);
        if (ctx.snap.valid) {
            StatusLine("Cross-check", ctx.crossCheckOk ? "VisualEngine <-> DataModel ok" : "failed", ctx.crossCheckOk);
            StatusLine("View matrix", ctx.snap.viewOk ? "plausible" : "implausible (ESP/aim off)", ctx.snap.viewOk);
            StatusLine("Players", std::to_string(ctx.snap.players.size()) + "  place " + std::to_string(ctx.snap.placeId), true);
            StatusLine("String layout", ctx.stringInfo, true);
        }
    }
    ImGui::Spacing();
    ImGui::Spacing();
    if (ImGui::Button("Unload", ImVec2(120.f, 0.f))) ctx.unloadRequested = true;
}

}  // namespace

namespace Ui {

void ApplyTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 10.f;
    s.ChildRounding = 8.f;
    s.FrameRounding = 5.f;
    s.GrabRounding = 5.f;
    s.PopupRounding = 6.f;
    s.ScrollbarRounding = 6.f;
    s.WindowBorderSize = 1.f;
    s.FrameBorderSize = 0.f;
    s.WindowPadding = ImVec2(0.f, 0.f);
    s.FramePadding = ImVec2(8.f, 5.f);
    s.ItemSpacing = ImVec2(10.f, 8.f);
    s.GrabMinSize = 12.f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_WindowBg] = kBgWindow;
    c[ImGuiCol_ChildBg] = kBgPanel;
    c[ImGuiCol_PopupBg] = kBgPanel;
    c[ImGuiCol_Border] = kBorder;
    c[ImGuiCol_FrameBg] = kBgFrame;
    c[ImGuiCol_FrameBgHovered] = kBgFrameHot;
    c[ImGuiCol_FrameBgActive] = kBgFrameHot;
    c[ImGuiCol_CheckMark] = kAccentHot;
    c[ImGuiCol_SliderGrab] = kAccent;
    c[ImGuiCol_SliderGrabActive] = kAccentHot;
    c[ImGuiCol_Button] = kBgFrame;
    c[ImGuiCol_ButtonHovered] = kAccentDim;
    c[ImGuiCol_ButtonActive] = kAccent;
    c[ImGuiCol_Header] = kAccentDim;
    c[ImGuiCol_HeaderHovered] = kAccent;
    c[ImGuiCol_HeaderActive] = kAccentHot;
    c[ImGuiCol_Separator] = kBorder;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = kBgFrameHot;
    c[ImGuiCol_ScrollbarGrabHovered] = kAccentDim;
    c[ImGuiCol_ScrollbarGrabActive] = kAccent;
}

bool IsCapturingKey() { return g_captureTarget != nullptr; }

void PollKeyCapture() {
    if (!g_captureTarget) return;
    if (g_waitRelease) {  // ignore the click that started the capture
        for (int vk = 1; vk < 255; ++vk)
            if (KeyDown(vk)) return;
        g_waitRelease = false;
        return;
    }
    if (KeyDown(VK_ESCAPE)) {
        g_captureTarget = nullptr;
        g_waitRelease = false;
        return;
    }
    for (int vk = 1; vk < 255; ++vk) {
        if (vk == VK_ESCAPE) continue;
        if (KeyDown(vk)) {
            *g_captureTarget = vk;
            g_captureTarget = nullptr;
            return;
        }
    }
}

void DrawMenu(UiContext& ctx, bool anchorTopLeft, bool resetPosition) {
    static Tab tab = Tab::Combat;
    ImGui::SetNextWindowSize(ImVec2(kMenuWidth, kMenuHeight), ImGuiCond_Always);
    if (anchorTopLeft)
        ImGui::SetNextWindowPos(ImVec2(0.f, 0.f), ImGuiCond_Always);
    else if (resetPosition)
        ImGui::SetNextWindowPos(ImVec2(60.f, 60.f), ImGuiCond_Always);
    else
        ImGui::SetNextWindowPos(ImVec2(60.f, 60.f), ImGuiCond_FirstUseEver);

    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                       ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                                       ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin("##azure", nullptr, flags)) {
        ImGui::End();
        return;
    }

    constexpr float kSide = 150.f;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.f, 12.f));
    ImGui::BeginChild("##side", ImVec2(kSide, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
    ImGui::SetWindowFontScale(1.35f);
    ImGui::TextUnformatted("AZURE");
    ImGui::SetWindowFontScale(1.f);
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::Spacing();
    struct Entry { const char* name; Tab id; };
    const Entry tabs[] = {{"Combat", Tab::Combat}, {"Visuals", Tab::Visuals}, {"Misc", Tab::Misc},
                          {"World", Tab::World},   {"Rage", Tab::Rage},       {"Settings", Tab::Settings}};
    for (const Entry& e : tabs)
        if (TabButton(e.name, tab == e.id, ImVec2(kSide - 24.f, 32.f))) tab = e.id;

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 34.f);
    const ImVec4 dot = ctx.attached ? ImVec4(0.45f, 0.85f, 0.60f, 1.f) : ImVec4(0.95f, 0.70f, 0.30f, 1.f);
    ImGui::TextColored(dot, "%s", ctx.attached ? "Attached" : "Waiting for Roblox");
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::SameLine(0.f, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.f, 12.f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kBgWindow);
    ImGui::BeginChild("##content", ImVec2(0.f, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_None);
    switch (tab) {
        case Tab::Combat: TabCombat(ctx.cfg); break;
        case Tab::Visuals: TabVisuals(ctx.cfg); break;
        case Tab::Misc: TabMisc(ctx.cfg); break;
        case Tab::World: TabWorld(ctx.cfg); break;
        case Tab::Rage: TabRage(ctx.cfg); break;
        case Tab::Settings: TabSettings(ctx); break;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::End();
}

void DrawOverlay(ImDrawList* dl, const Snapshot& snap, const Settings& cfg, Vec2 scale, bool hasAimTarget,
                 Vec2 aimTarget) {
    if (!snap.valid || !snap.viewOk) return;

    const ImU32 accent = ImGui::ColorConvertFloat4ToU32(ImVec4(cfg.espColor[0], cfg.espColor[1], cfg.espColor[2], 1.f));
    const ImU32 shadow = IM_COL32(0, 0, 0, 200);

    if (cfg.aimEnabled && cfg.aimDrawFov) {
        const ImVec2 c(snap.viewport.x * 0.5f * scale.x, snap.viewport.y * 0.5f * scale.y);
        dl->AddCircle(c, cfg.aimFov * scale.x, IM_COL32(70, 133, 250, 170), 96, 1.5f);
    }
    if (hasAimTarget)
        dl->AddCircleFilled(ImVec2(aimTarget.x * scale.x, aimTarget.y * scale.y), 3.f, IM_COL32(255, 255, 255, 220));

    if (!cfg.espEnabled) return;
    const PlayerInfo* me = snap.Local();
    const Vec3 origin = me && me->rootPrimitive ? me->pos : snap.cameraPos;

    // Box extents around HumanoidRootPart centre, in studs. APPROXIMATE: R6 and R15 differ slightly.
    constexpr float kTop = 2.6f, kBottom = 3.0f;

    for (const PlayerInfo& p : snap.players) {
        if (p.isLocal || p.rootPrimitive == 0 || p.health <= 0.f) continue;
        if (cfg.espTeamCheck && me && p.team != 0 && p.team == me->team) continue;
        const float dist = Length(p.pos - origin);
        if (dist > cfg.espMaxDist) continue;

        Vec2 top{}, bot{};
        if (!WorldToScreen(snap.view, p.pos + Vec3{0.f, kTop, 0.f}, snap.viewport, top)) continue;
        if (!WorldToScreen(snap.view, p.pos - Vec3{0.f, kBottom, 0.f}, snap.viewport, bot)) continue;

        const float h = (bot.y - top.y) * scale.y;
        if (h < 2.f || h > 4000.f) continue;
        const float w = h * 0.5f;
        const float cx = (top.x + bot.x) * 0.5f * scale.x;
        const ImVec2 mn(cx - w * 0.5f, top.y * scale.y);
        const ImVec2 mx(cx + w * 0.5f, bot.y * scale.y);

        if (cfg.espBox) {
            dl->AddRect(mn, mx, shadow, 0.f, 0, 3.f);
            dl->AddRect(mn, mx, accent, 0.f, 0, 1.5f);
        }
        if (cfg.espHealth && p.maxHealth > 0.f) {
            const float f = std::clamp(p.health / p.maxHealth, 0.f, 1.f);
            const float x = mn.x - 6.f;
            dl->AddRectFilled(ImVec2(x - 1.f, mn.y - 1.f), ImVec2(x + 3.f, mx.y + 1.f), shadow);
            const ImU32 hc = IM_COL32(static_cast<int>(255 * (1.f - f)), static_cast<int>(220 * f + 30), 60, 255);
            dl->AddRectFilled(ImVec2(x, mx.y - (mx.y - mn.y) * f), ImVec2(x + 2.f, mx.y), hc);
        }
        if (cfg.espName) {
            const ImVec2 ts = ImGui::CalcTextSize(p.name.c_str());
            const ImVec2 pos(cx - ts.x * 0.5f, mn.y - ts.y - 3.f);
            dl->AddText(ImVec2(pos.x + 1.f, pos.y + 1.f), shadow, p.name.c_str());
            dl->AddText(pos, IM_COL32(235, 242, 255, 255), p.name.c_str());
        }
        if (cfg.espDistance) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.0f studs", dist);
            const ImVec2 ts = ImGui::CalcTextSize(buf);
            const ImVec2 pos(cx - ts.x * 0.5f, mx.y + 2.f);
            dl->AddText(ImVec2(pos.x + 1.f, pos.y + 1.f), shadow, buf);
            dl->AddText(pos, IM_COL32(170, 190, 230, 255), buf);
        }
        if (cfg.espTracers)
            dl->AddLine(ImVec2(snap.viewport.x * 0.5f * scale.x, snap.viewport.y * scale.y), ImVec2(cx, mx.y), accent, 1.f);
    }
}

}  // namespace Ui
