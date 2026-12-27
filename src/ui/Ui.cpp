#include "Ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Features.hpp"  // KeyDown
#include "imgui.h"

namespace {

// ---- palette: near-black flat theme, one accent, dim secondary text --------------------------
const ImVec4 kAccent(0.30f, 0.48f, 0.95f, 1.00f);
const ImVec4 kBg(0.039f, 0.043f, 0.055f, 1.00f);
const ImVec4 kFrame(0.086f, 0.094f, 0.122f, 1.00f);
const ImVec4 kHover(0.118f, 0.129f, 0.165f, 1.00f);
const ImVec4 kBorder(0.137f, 0.149f, 0.192f, 1.00f);
const ImVec4 kText(0.90f, 0.92f, 0.97f, 1.00f);
const ImVec4 kTextDim(0.52f, 0.55f, 0.63f, 1.00f);

ImU32 U32(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

enum class Tab { Combat, Visuals, Misc, World, Rage, Settings };
constexpr float kSideWidth = 190.f;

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

// Row helper: prints `label` at the current line's left edge (unless it starts with "##", in which
// case no text is printed) and returns {lineStartX, lineY, availWidth} so the caller can right-align
// a value/control against the same row before the native widget goes on the line beneath it.
struct Row {
    float startX, y, avail;
};
Row BeginRow(const char* label) {
    Row r{ImGui::GetCursorPosX(), ImGui::GetCursorPosY(), ImGui::GetContentRegionAvail().x};
    if (!(label[0] == '#' && label[1] == '#')) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
    } else {
        // No visible label, but PlaceRight()'s SameLine() needs an item on this line to anchor to.
        ImGui::Dummy(ImVec2(0.f, ImGui::GetTextLineHeight()));
    }
    return r;
}
void PlaceRight(const Row& r, float width) {
    ImGui::SameLine();
    ImGui::SetCursorPosX(r.startX + r.avail - width);
}

// ---- icons: simple vector glyphs, no icon font needed --------------------------------------------
void DrawIcon(ImDrawList* dl, Tab t, ImVec2 c, float r, ImU32 col) {
    switch (t) {
        case Tab::Combat:
            dl->AddCircle(c, r, col, 16, 1.5f);
            dl->AddCircleFilled(c, 1.4f, col);
            dl->AddLine(ImVec2(c.x - r - 3.f, c.y), ImVec2(c.x - r + 2.f, c.y), col, 1.5f);
            dl->AddLine(ImVec2(c.x + r - 2.f, c.y), ImVec2(c.x + r + 3.f, c.y), col, 1.5f);
            dl->AddLine(ImVec2(c.x, c.y - r - 3.f), ImVec2(c.x, c.y - r + 2.f), col, 1.5f);
            dl->AddLine(ImVec2(c.x, c.y + r - 2.f), ImVec2(c.x, c.y + r + 3.f), col, 1.5f);
            break;
        case Tab::Visuals:
            dl->AddBezierCubic(ImVec2(c.x - r, c.y), ImVec2(c.x - r * 0.4f, c.y - r * 0.9f),
                               ImVec2(c.x + r * 0.4f, c.y - r * 0.9f), ImVec2(c.x + r, c.y), col, 1.4f);
            dl->AddBezierCubic(ImVec2(c.x - r, c.y), ImVec2(c.x - r * 0.4f, c.y + r * 0.9f),
                               ImVec2(c.x + r * 0.4f, c.y + r * 0.9f), ImVec2(c.x + r, c.y), col, 1.4f);
            dl->AddCircle(c, r * 0.5f, col, 10, 1.3f);
            dl->AddCircleFilled(c, r * 0.2f, col);
            break;
        case Tab::Misc:
            dl->AddCircleFilled(ImVec2(c.x - r * 0.7f, c.y), 1.6f, col);
            dl->AddCircleFilled(c, 1.6f, col);
            dl->AddCircleFilled(ImVec2(c.x + r * 0.7f, c.y), 1.6f, col);
            break;
        case Tab::World:
            dl->AddCircle(c, r, col, 20, 1.4f);
            dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, 1.2f);
            dl->AddBezierCubic(ImVec2(c.x, c.y - r), ImVec2(c.x - r * 0.55f, c.y - r * 0.3f),
                               ImVec2(c.x - r * 0.55f, c.y + r * 0.3f), ImVec2(c.x, c.y + r), col, 1.2f);
            dl->AddBezierCubic(ImVec2(c.x, c.y - r), ImVec2(c.x + r * 0.55f, c.y - r * 0.3f),
                               ImVec2(c.x + r * 0.55f, c.y + r * 0.3f), ImVec2(c.x, c.y + r), col, 1.2f);
            break;
        case Tab::Rage: {
            const ImVec2 p1(c.x, c.y - r), p2(c.x - r * 0.75f, c.y + r * 0.75f), p3(c.x + r * 0.75f, c.y + r * 0.75f);
            dl->AddTriangle(p1, p2, p3, col, 1.5f);
            dl->AddCircleFilled(ImVec2(c.x, c.y + r * 0.1f), r * 0.26f, col);
            break;
        }
        case Tab::Settings:
            dl->AddCircle(c, r * 0.5f, col, 12, 1.4f);
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 3.14159265f / 3.f;
                const ImVec2 inner(c.x + std::cos(a) * r * 0.65f, c.y + std::sin(a) * r * 0.65f);
                const ImVec2 outer(c.x + std::cos(a) * r * 1.05f, c.y + std::sin(a) * r * 1.05f);
                dl->AddLine(inner, outer, col, 1.5f);
            }
            break;
    }
}

bool NavItem(const char* label, Tab id, Tab& current, float width) {
    ImGui::PushID(label);
    const ImVec2 size(width, 36.f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##nav", size);
    const bool hovered = ImGui::IsItemHovered();
    const bool active = (id == current);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (active)
        dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), U32(kAccent), 8.f);
    else if (hovered)
        dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), U32(kHover), 8.f);
    DrawIcon(dl, id, ImVec2(p.x + 20.f, p.y + size.y * 0.5f), 7.f,
            active ? IM_COL32(255, 255, 255, 255) : U32(kTextDim));
    const ImU32 tcol = active ? IM_COL32(255, 255, 255, 255) : U32(kText);
    dl->AddText(ImVec2(p.x + 40.f, p.y + (size.y - ImGui::GetTextLineHeight()) * 0.5f), tcol, label);
    if (clicked) current = id;
    ImGui::PopID();
    return clicked;
}

// ---- small widgets, restyled to match the reference menu: label left, control right -------------
void Section(const char* title) {
    ImGui::Dummy(ImVec2(0.f, 6.f));
    ImGui::TextColored(kTextDim, "%s", title);
    ImGui::Dummy(ImVec2(0.f, 4.f));
}

void Hint(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// Rounded pill switch. Replaces the old native checkbox look; same bound bool, right-aligned.
void Toggle(const char* label, bool* v) {
    ImGui::PushID(label);
    const Row row = BeginRow(label);
    constexpr float w = 34.f, h = 18.f;
    PlaceRight(row, w);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##sw", ImVec2(w, h));
    if (ImGui::IsItemClicked()) *v = !*v;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 bg = *v ? U32(kAccent) : U32(kFrame);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bg, h * 0.5f);
    const float cx = *v ? p.x + w - h * 0.5f : p.x + h * 0.5f;
    dl->AddCircleFilled(ImVec2(cx, p.y + h * 0.5f), h * 0.5f - 2.f, IM_COL32(235, 238, 245, 255));
    ImGui::PopID();
}

// Label (optional) + right-aligned formatted value on one line, full-width slider track below.
void SliderRow(const char* label, float* v, float lo, float hi, const char* fmt) {
    ImGui::PushID(label);
    const Row row = BeginRow(label);
    char buf[32];
    std::snprintf(buf, sizeof(buf), fmt, static_cast<double>(*v));
    const ImVec2 ts = ImGui::CalcTextSize(buf);
    PlaceRight(row, ts.x);
    ImGui::TextColored(kTextDim, "%s", buf);
    ImGui::SetCursorPosX(row.startX);
    ImGui::SetNextItemWidth(row.avail);
    ImGui::SliderFloat("##s", v, lo, hi, "");
    ImGui::PopID();
    ImGui::Dummy(ImVec2(0.f, 2.f));
}

// Label + right-aligned keybind button (press to capture, right-click to clear).
void KeyBind(const char* label, int* vk) {
    ImGui::PushID(label);
    const Row row = BeginRow(label);
    const bool waiting = (g_captureTarget == vk);
    const std::string text = waiting ? "press a key..." : KeyName(*vk);
    constexpr float w = 140.f;
    PlaceRight(row, w);
    if (ImGui::Button(text.c_str(), ImVec2(w, 0.f))) {
        g_captureTarget = vk;
        g_waitRelease = true;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        *vk = 0;
        if (waiting) g_captureTarget = nullptr;
    }
    ImGui::PopID();
}

// Label above, full-width dropdown below.
void ComboRow(const char* label, int* cur, const char* const items[], int count) {
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("##c", cur, items, count);
    ImGui::PopID();
    ImGui::Dummy(ImVec2(0.f, 2.f));
}

// ---- tabs (unchanged options/fields, restyled widgets) -------------------------------------------
void TabCombat(Settings& c) {
    Section("Aim assist");
    Toggle("Enabled", &c.aimEnabled);
    KeyBind("Aim key", &c.aimKey);
    const char* targets[] = {"Head (approx.)", "Chest"};
    ComboRow("Target", &c.aimTarget, targets, 2);
    SliderRow("FOV", &c.aimFov, 10.f, 600.f, "%.0f px");
    SliderRow("Smoothing", &c.aimSmooth, 1.f, 30.f, "%.1f");
    SliderRow("Sensitivity", &c.aimSens, 0.1f, 5.f, "%.2f");
    SliderRow("Max distance", &c.aimMaxDist, 50.f, 3000.f, "%.0f studs");
    Toggle("Team check", &c.aimTeamCheck);
    Toggle("Draw FOV circle", &c.aimDrawFov);
    Hint("Sensitivity is uncalibrated: raise it if the aim undershoots, lower it if it oscillates.");
}

void TabVisuals(Settings& c) {
    Section("ESP");
    Toggle("Enabled", &c.espEnabled);
    Toggle("Box", &c.espBox);
    Toggle("Name", &c.espName);
    Toggle("Health bar", &c.espHealth);
    Toggle("Distance", &c.espDistance);
    Toggle("Tracers", &c.espTracers);
    Toggle("Hide teammates", &c.espTeamCheck);
    SliderRow("Max distance", &c.espMaxDist, 50.f, 5000.f, "%.0f studs");
    ImGui::TextUnformatted("Color");
    ImGui::SameLine();
    ImGui::ColorEdit3("##espcolor", c.espColor, ImGuiColorEditFlags_NoInputs);
}

void TabMisc(Settings& c) {
    Section("Movement");
    Toggle("Walk speed", &c.speedEnabled);
    SliderRow("##speed", &c.speed, 8.f, 200.f, "%.0f");
    Toggle("Jump power", &c.jumpEnabled);
    SliderRow("##jump", &c.jumpPower, 20.f, 300.f, "%.0f");
    Toggle("Infinite jump", &c.infiniteJump);
    Hint("Values are restored when a feature is switched off.");
}

void TabWorld(Settings& c) {
    Section("Camera");
    Toggle("Field of view", &c.fovEnabled);
    SliderRow("##fov", &c.fovDegrees, 30.f, 120.f, "%.0f deg");
    Section("Physics");
    Toggle("Gravity", &c.gravityEnabled);
    SliderRow("##grav", &c.gravity, 0.f, 400.f, "%.1f");
    Section("Lighting");
    Toggle("Brightness", &c.brightnessEnabled);
    SliderRow("##bright", &c.brightness, 0.f, 10.f, "%.1f");
    Toggle("Remove fog", &c.noFog);
    Toggle("Disable shadows", &c.noShadows);
}

void TabRage(Settings& c) {
    Section("Rage aim");
    Toggle("Enabled", &c.rageAim);
    KeyBind("Rage key", &c.rageKey);
    Hint("Snaps instantly to the closest target on screen, no FOV limit. Uses the team check and distance from Combat.");
    Section("Fly");
    Toggle("Fly", &c.fly);
    SliderRow("Fly speed", &c.flySpeed, 10.f, 250.f, "%.0f");
    Hint("W/A/S/D move relative to the camera, Space up, Left Ctrl down. Hovers when idle.");
    Section("Teleport");
    KeyBind("Nearest player", &c.teleportKey);
}

void StatusLine(const char* key, const std::string& value) {
    ImGui::TextColored(kTextDim, "%s", key);
    ImGui::SameLine(190.f);
    ImGui::TextUnformatted(value.c_str());
}

void TabSettings(UiContext& ctx) {
    Settings& c = ctx.cfg;
    Section("Interface");
    KeyBind("Menu key", &c.menuKey);
    Hint("Left-click a bind to change it, right-click to clear, Esc cancels.");
    Toggle("Stream proof", &c.streamProof);
    StatusLine("Capture hiding", ctx.streamProofStatus);

    Section("Status");
    StatusLine("Roblox", ctx.attached ? ("attached, PID " + std::to_string(ctx.pid)) : ctx.attachStatus);
    if (ctx.attached) {
        const bool pinned = !ctx.offsets.expectedVersion.empty();
        StatusLine("Build", ctx.versionFolder.empty() ? "unknown" : ctx.versionFolder);
        StatusLine("Offsets pinned", pinned ? "yes (" + ctx.offsets.expectedVersion + ")" : "no (see README)");
        StatusLine("Offsets file", ctx.offsetReport.fileFound ? ("offsets.txt, " + std::to_string(ctx.offsetReport.applied) + " applied") : "built-in defaults");
        StatusLine("Game state", ctx.snap.status);
        if (ctx.snap.valid) {
            StatusLine("Cross-check", ctx.crossCheckOk ? "VisualEngine <-> DataModel ok" : "failed");
            StatusLine("View matrix", ctx.snap.viewOk ? "plausible" : "implausible (ESP/aim off)");
            StatusLine("Players", std::to_string(ctx.snap.players.size()) + "  place " + std::to_string(ctx.snap.placeId));
            StatusLine("String layout", ctx.stringInfo);
        }
    }
    ImGui::Dummy(ImVec2(0.f, 10.f));
    if (ImGui::Button("Unload", ImVec2(120.f, 0.f))) ctx.unloadRequested = true;
}

}  // namespace

namespace Ui {

void ApplyTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 14.f;
    s.ChildRounding = 10.f;
    s.FrameRounding = 7.f;
    s.GrabRounding = 9.f;
    s.PopupRounding = 8.f;
    s.ScrollbarRounding = 9.f;
    s.TabRounding = 7.f;
    s.WindowBorderSize = 0.f;
    s.ChildBorderSize = 0.f;
    s.FrameBorderSize = 0.f;
    s.WindowPadding = ImVec2(0.f, 0.f);
    s.FramePadding = ImVec2(8.f, 5.f);
    s.ItemSpacing = ImVec2(10.f, 9.f);
    s.GrabMinSize = 10.f;
    s.ScrollbarSize = 9.f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_WindowBg] = kBg;
    c[ImGuiCol_ChildBg] = kBg;
    c[ImGuiCol_PopupBg] = kFrame;
    c[ImGuiCol_Border] = kBorder;
    c[ImGuiCol_FrameBg] = kFrame;
    c[ImGuiCol_FrameBgHovered] = kHover;
    c[ImGuiCol_FrameBgActive] = kHover;
    c[ImGuiCol_CheckMark] = kAccent;
    c[ImGuiCol_SliderGrab] = kAccent;
    c[ImGuiCol_SliderGrabActive] = kAccent;
    c[ImGuiCol_Button] = kFrame;
    c[ImGuiCol_ButtonHovered] = kHover;
    c[ImGuiCol_ButtonActive] = kAccent;
    c[ImGuiCol_Header] = kAccent;
    c[ImGuiCol_HeaderHovered] = kAccent;
    c[ImGuiCol_HeaderActive] = kAccent;
    c[ImGuiCol_Separator] = kBorder;
    c[ImGuiCol_ScrollbarBg] = kBg;
    c[ImGuiCol_ScrollbarGrab] = kFrame;
    c[ImGuiCol_ScrollbarGrabHovered] = kHover;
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
    if (!ImGui::Begin("##lust", nullptr, flags)) {
        ImGui::End();
        return;
    }

    // ---- sidebar: brand mark, nav list, attach status footer --------------------------------
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.f, 16.f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kBg);
    ImGui::BeginChild("##side", ImVec2(kSideWidth, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);

    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + 28.f, p.y + 28.f), U32(kAccent), 8.f);
        const ImVec2 ts = ImGui::CalcTextSize("L");
        dl->AddText(ImVec2(p.x + 14.f - ts.x * 0.5f, p.y + 14.f - ts.y * 0.5f), IM_COL32(255, 255, 255, 255), "L");
        ImGui::SetCursorScreenPos(ImVec2(p.x + 38.f, p.y + 5.f));
        ImGui::TextUnformatted("Lust");
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 42.f));
    }

    struct Entry { const char* name; Tab id; };
    const Entry tabs[] = {{"Combat", Tab::Combat}, {"Visuals", Tab::Visuals}, {"Misc", Tab::Misc},
                          {"World", Tab::World},   {"Rage", Tab::Rage},       {"Settings", Tab::Settings}};
    const float navWidth = kSideWidth - 28.f;
    for (const Entry& e : tabs) {
        NavItem(e.name, e.id, tab, navWidth);
        ImGui::Dummy(ImVec2(0.f, 4.f));
    }

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 44.f);
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddCircleFilled(ImVec2(p.x + 14.f, p.y + 14.f), 14.f, U32(kFrame));
        const ImVec2 ts = ImGui::CalcTextSize("L");
        dl->AddText(ImVec2(p.x + 14.f - ts.x * 0.5f, p.y + 14.f - ts.y * 0.5f), U32(kText), "L");
        const ImU32 dot = ctx.attached ? IM_COL32(70, 200, 125, 255) : U32(kTextDim);
        dl->AddCircleFilled(ImVec2(p.x + 24.f, p.y + 22.f), 4.f, dot);
        ImGui::SetCursorScreenPos(ImVec2(p.x + 34.f, p.y + 7.f));
        ImGui::TextColored(kText, "%s", ctx.attached ? "Attached" : "Waiting");
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    // ---- content: current tab's title + its options -----------------------------------------
    ImGui::SameLine(0.f, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.f, 18.f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kBg);
    ImGui::BeginChild("##content", ImVec2(0.f, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_None);

    static const char* kTabTitles[] = {"Combat", "Visuals", "Misc", "World", "Rage", "Settings"};
    ImGui::TextUnformatted(kTabTitles[static_cast<int>(tab)]);
    ImGui::Dummy(ImVec2(0.f, 4.f));
    {
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + ImGui::GetContentRegionAvail().x, p0.y);
        ImGui::GetWindowDrawList()->AddLine(p0, p1, U32(kBorder), 1.f);
    }
    ImGui::Dummy(ImVec2(0.f, 10.f));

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
        dl->AddCircle(c, cfg.aimFov * scale.x, IM_COL32(56, 107, 224, 255), 96, 1.f);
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
