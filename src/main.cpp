// Fear Lust - external Roblox overlay. Transparent click-through DX11 window + Dear ImGui.
#include <windows.h>

#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi.h>

#include <filesystem>
#include <string>

#include "Features.hpp"
#include "Game.hpp"
#include "Memory.hpp"
#include "Offsets.hpp"
#include "Settings.hpp"
#include "Ui.hpp"
#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"
#include "imgui.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011  // Windows 10 2004+: window is invisible to capture, still visible on screen
#endif

namespace {

struct Gfx {
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* swap = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    UINT width = 0, height = 0;
};

Gfx g;
bool g_running = true;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return TRUE;
    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;  // clicking the menu must not steal focus from the game
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void CreateTarget() {
    ID3D11Texture2D* back = nullptr;
    if (SUCCEEDED(g.swap->GetBuffer(0, IID_PPV_ARGS(&back))) && back) {
        g.device->CreateRenderTargetView(back, nullptr, &g.rtv);
        back->Release();
    }
}

void ReleaseTarget() {
    if (g.rtv) {
        g.rtv->Release();
        g.rtv = nullptr;
    }
}

bool InitGfx(HWND hwnd, UINT w, UINT h) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 1;
    sd.BufferDesc.Width = w;
    sd.BufferDesc.Height = h;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got{};
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                             D3D11_SDK_VERSION, &sd, &g.swap, &g.device, &got, &g.ctx)))
        return false;
    g.width = w;
    g.height = h;
    CreateTarget();
    return g.rtv != nullptr;
}

void ResizeGfx(UINT w, UINT h) {
    if (!g.swap || w == 0 || h == 0 || (w == g.width && h == g.height)) return;
    ReleaseTarget();
    g.swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    g.width = w;
    g.height = h;
    CreateTarget();
}

void ShutdownGfx() {
    ReleaseTarget();
    if (g.swap) g.swap->Release();
    if (g.ctx) g.ctx->Release();
    if (g.device) g.device->Release();
    g = Gfx{};
}

void SetClickThrough(HWND hwnd, bool through) {
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    const LONG_PTR want = through ? (ex | WS_EX_TRANSPARENT) : (ex & ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT));
    if (want != ex) SetWindowLongPtrW(hwnd, GWL_EXSTYLE, want);
}

std::string ApplyStreamProof(HWND hwnd, bool on) {
    if (SetWindowDisplayAffinity(hwnd, on ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE)) return on ? "on" : "off";
    return "failed, GetLastError=" + std::to_string(GetLastError());
}

std::filesystem::path ExeDir() {
    wchar_t buf[MAX_PATH * 2] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    return std::filesystem::path(std::wstring(buf, n)).parent_path();
}

}  // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    SetProcessDPIAware();

    OffsetTable offsets;
    const OffsetLoadReport offsetReport = LoadOffsetOverrides(offsets, ExeDir() / "offsets.txt");

    // ---- overlay window ----------------------------------------------------------------------
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"FearLustOverlay";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    RegisterClassExW(&wc);

    const int menuW = static_cast<int>(Ui::kMenuWidth), menuH = static_cast<int>(Ui::kMenuHeight);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName,
                                L"Fear Lust", WS_POPUP, (GetSystemMetrics(SM_CXSCREEN) - menuW) / 2,
                                (GetSystemMetrics(SM_CYSCREEN) - menuH) / 2, menuW, menuH, nullptr, nullptr, hInst,
                                nullptr);
    if (!hwnd) {
        MessageBoxW(nullptr, L"Could not create the overlay window.", L"Fear Lust", MB_ICONERROR);
        return 1;
    }
    SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
    const MARGINS margins{-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    if (!InitGfx(hwnd, static_cast<UINT>(menuW), static_cast<UINT>(menuH))) {
        MessageBoxW(nullptr, L"Direct3D 11 initialisation failed.", L"Fear Lust", MB_ICONERROR);
        DestroyWindow(hwnd);
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    if (GetFileAttributesA("C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES)
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.f);
    Ui::ApplyTheme();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g.device, g.ctx);

    // ---- state -------------------------------------------------------------------------------
    Settings cfg;
    Process proc;
    Game game(proc, offsets);
    Features features;
    HWND gameWnd = nullptr;
    std::string attachStatus = "Waiting for Roblox";
    std::string streamStatus = "off";
    bool streamApplied = false;
    ULONGLONG lastAttachTry = 0, lastWindowFind = 0, lastTopmost = 0;
    bool menuOpen = true;
    bool menuKeyWasDown = false;
    bool shown = false;
    bool lastAttached = false;
    bool firstFrame = true;
    int posX = 0, posY = 0, posW = 0, posH = 0;
    Snapshot lastValid;  // for restoring values on exit

    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    shown = true;

    while (g_running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) g_running = false;
        }
        if (!g_running) break;

        const ULONGLONG now = GetTickCount64();

        // ---- attach management ---------------------------------------------------------------
        if (proc.IsOpen() && !proc.Alive()) {
            proc.Detach();
            game.Reset();
            gameWnd = nullptr;
            attachStatus = "Roblox exited, waiting for it to start again";
        }
        if (!proc.IsOpen() && now - lastAttachTry > 500) {
            lastAttachTry = now;
            std::string err;
            if (proc.Attach(err)) {
                if (!offsets.expectedVersion.empty() && offsets.expectedVersion != proc.VersionFolder()) {
                    attachStatus = "build mismatch: offsets pinned to " + offsets.expectedVersion + ", running " +
                                   (proc.VersionFolder().empty() ? "unknown" : proc.VersionFolder());
                    proc.Detach();
                } else {
                    game.Reset();
                    gameWnd = nullptr;
                    attachStatus = "attached";
                }
            } else {
                attachStatus = err;
            }
        }
        const bool attached = proc.IsOpen();
        if (attached && (gameWnd == nullptr || !IsWindow(gameWnd) || now - lastWindowFind > 1000)) {
            lastWindowFind = now;
            gameWnd = FindMainWindow(proc.Pid());
        }

        // ---- menu key + keybind capture ------------------------------------------------------
        Ui::PollKeyCapture();
        const bool keyDown = KeyDown(cfg.menuKey);
        if (keyDown && !menuKeyWasDown && !Ui::IsCapturingKey()) menuOpen = !menuOpen;
        menuKeyWasDown = keyDown;

        // ---- overlay geometry + visibility ---------------------------------------------------
        RECT rc{};
        bool gameUsable = attached && gameWnd && IsWindow(gameWnd) && !IsIconic(gameWnd) &&
                          GetClientRect(gameWnd, &rc) && rc.right > 0 && rc.bottom > 0;
        int x, y, w, h;
        if (gameUsable) {
            POINT pt{0, 0};
            ClientToScreen(gameWnd, &pt);
            x = pt.x;
            y = pt.y;
            w = rc.right;
            h = rc.bottom;
        } else {
            w = menuW;
            h = menuH;
            x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
            y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
        }
        bool wantShow;
        if (gameUsable) {
            const HWND fg = GetForegroundWindow();
            wantShow = (fg == gameWnd || fg == hwnd);
        } else {
            wantShow = menuOpen;
        }
        if (wantShow != shown) {
            ShowWindow(hwnd, wantShow ? SW_SHOWNOACTIVATE : SW_HIDE);
            shown = wantShow;
        }
        if (!shown) {
            features.Update(proc, offsets, game.Update({}), cfg, gameWnd, true);  // keep game state fresh, no input features
            Sleep(30);
            continue;
        }
        if (x != posX || y != posY || w != posW || h != posH || now - lastTopmost > 1000) {
            SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
            posX = x; posY = y; posW = w; posH = h;
            lastTopmost = now;
        }
        ResizeGfx(static_cast<UINT>(w), static_cast<UINT>(h));
        if (cfg.streamProof != streamApplied) {
            streamStatus = ApplyStreamProof(hwnd, cfg.streamProof);
            streamApplied = cfg.streamProof;
        }
        SetClickThrough(hwnd, !menuOpen);

        // ---- game state + features -----------------------------------------------------------
        Snapshot empty;
        const Snapshot* snapPtr = &empty;
        if (attached) {
            snapPtr = &game.Update({static_cast<float>(w), static_cast<float>(h)});
            features.Update(proc, offsets, *snapPtr, cfg, gameWnd, menuOpen);
            if (snapPtr->valid) lastValid = *snapPtr;
        }
        const Snapshot& snap = *snapPtr;

        // ---- render --------------------------------------------------------------------------
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        if (snap.valid && snap.viewport.x > 0.f && snap.viewport.y > 0.f) {
            const Vec2 scale{static_cast<float>(w) / snap.viewport.x, static_cast<float>(h) / snap.viewport.y};
            Ui::DrawOverlay(ImGui::GetBackgroundDrawList(), snap, cfg, scale, features.HasAimTarget(), features.AimTarget());
        }

        UiContext ui{cfg, snap, attached, attachStatus, attached ? proc.Pid() : 0, attached ? proc.VersionFolder() : "",
                     offsets, offsetReport, game.CrossCheckOk(), game.StringModeInfo(), streamStatus};
        if (menuOpen) {
            Ui::DrawMenu(ui, !gameUsable, firstFrame || lastAttached != gameUsable);
            if (ui.unloadRequested) g_running = false;
        }
        lastAttached = gameUsable;
        firstFrame = false;

        ImGui::Render();
        const float clear[4] = {0.f, 0.f, 0.f, 0.f};
        g.ctx->OMSetRenderTargets(1, &g.rtv, nullptr);
        g.ctx->ClearRenderTargetView(g.rtv, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g.swap->Present(1, 0);
    }

    // ---- shutdown: put modified values back while the target is still alive ---------------------
    if (proc.IsOpen() && proc.Alive()) {
        const Snapshot& fresh = game.Update({});
        features.ReleaseAll(proc, offsets, fresh.valid ? fresh : lastValid);
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    ShutdownGfx();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInst);
    return 0;
}
