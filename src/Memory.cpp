#include "Memory.hpp"

#include <tlhelp32.h>

#include <algorithm>
#include <cwctype>
#include <vector>

namespace {

std::string ToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

bool EqualsNoCase(const wchar_t* a, const wchar_t* b) { return _wcsicmp(a, b) == 0; }

DWORD FindProcessId(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD best = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (EqualsNoCase(pe.szExeFile, exeName)) {
                // Prefer an instance that owns a visible window (the game, not a helper).
                if (best == 0 || FindMainWindow(pe.th32ProcessID) != nullptr) best = pe.th32ProcessID;
                if (FindMainWindow(pe.th32ProcessID) != nullptr) break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return best;
}

bool FindModule(DWORD pid, const wchar_t* name, uintptr_t& base, size_t& size) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (EqualsNoCase(me.szModule, name)) {
                base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
                size = me.modBaseSize;
                found = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

}  // namespace

bool Process::Attach(std::string& error) {
    Detach();
    const DWORD pid = FindProcessId(L"RobloxPlayerBeta.exe");
    if (pid == 0) {
        error = "Waiting for Roblox";
        return false;
    }
    if (FindMainWindow(pid) == nullptr) {
        error = "Roblox found, waiting for its window";
        return false;
    }
    HANDLE h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
                               PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
                           FALSE, pid);
    if (!h) {
        error = "OpenProcess failed, GetLastError=" + std::to_string(GetLastError());
        return false;
    }
    uintptr_t base = 0;
    size_t size = 0;
    if (!FindModule(pid, L"RobloxPlayerBeta.exe", base, size) || base == 0 || size == 0) {
        error = "main module not found, GetLastError=" + std::to_string(GetLastError());
        CloseHandle(h);
        return false;
    }
    handle_ = h;
    pid_ = pid;
    base_ = base;
    moduleSize_ = size;

    // Module identity: valid PE header and SizeOfImage must equal the module size the loader reports.
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    bool ok = Read(base, dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 &&
              dos.e_lfanew < 0x1000 && Read(base + static_cast<uintptr_t>(dos.e_lfanew), nt) &&
              nt.Signature == IMAGE_NT_SIGNATURE && nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    if (!ok) {
        error = "module header unreadable or not a PE64 image (access may be blocked)";
        Detach();
        return false;
    }
    if (nt.OptionalHeader.SizeOfImage != size) {
        error = "SizeOfImage does not match module size";
        Detach();
        return false;
    }

    // Version folder from the image path: ...\Versions\version-xxxxxxxx\RobloxPlayerBeta.exe
    wchar_t path[MAX_PATH * 2] = {};
    DWORD len = static_cast<DWORD>(std::size(path));
    if (QueryFullProcessImageNameW(h, 0, path, &len)) {
        std::wstring p(path, len);
        const size_t last = p.find_last_of(L"\\/");
        if (last != std::wstring::npos) {
            const size_t prev = p.find_last_of(L"\\/", last - 1);
            if (prev != std::wstring::npos) versionFolder_ = ToUtf8(p.substr(prev + 1, last - prev - 1));
        }
    }
    return true;
}

void Process::Detach() {
    if (handle_) CloseHandle(handle_);
    handle_ = nullptr;
    pid_ = 0;
    base_ = 0;
    moduleSize_ = 0;
    versionFolder_.clear();
}

bool Process::Alive() const {
    return handle_ && WaitForSingleObject(handle_, 0) == WAIT_TIMEOUT;
}

bool Process::ReadRaw(uintptr_t addr, void* out, size_t size) const {
    if (!handle_ || size == 0) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(handle_, reinterpret_cast<LPCVOID>(addr), out, size, &got) && got == size;
}

bool Process::WriteRaw(uintptr_t addr, const void* data, size_t size) const {
    if (!handle_ || size == 0) return false;
    SIZE_T put = 0;
    return WriteProcessMemory(handle_, reinterpret_cast<LPVOID>(addr), data, size, &put) && put == size;
}

namespace {
struct FindCtx {
    DWORD pid;
    HWND best;
    long long bestArea;
};
BOOL CALLBACK EnumProc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<FindCtx*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->pid || !IsWindowVisible(hwnd)) return TRUE;
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return TRUE;
    const long long area = static_cast<long long>(rc.right - rc.left) * (rc.bottom - rc.top);
    if (area > ctx->bestArea) {
        ctx->bestArea = area;
        ctx->best = hwnd;
    }
    return TRUE;
}
}  // namespace

HWND FindMainWindow(DWORD pid) {
    FindCtx ctx{pid, nullptr, 0};
    EnumWindows(EnumProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.best;
}
