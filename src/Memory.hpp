#pragma once
#include <windows.h>

#include <cstdint>
#include <string>

// External process access. Every read is all-or-nothing: a partial read is a failure.
class Process {
public:
    ~Process() { Detach(); }

    // Finds RobloxPlayerBeta.exe, opens it, resolves + validates the main module.
    // On failure returns false and fills `error` (includes GetLastError where relevant).
    bool Attach(std::string& error);
    void Detach();
    bool Alive() const;

    bool ReadRaw(uintptr_t addr, void* out, size_t size) const;
    bool WriteRaw(uintptr_t addr, const void* data, size_t size) const;

    template <class T>
    bool Read(uintptr_t addr, T& out) const {
        return ReadRaw(addr, &out, sizeof(T));
    }
    template <class T>
    T ReadOr(uintptr_t addr, T fallback = T{}) const {
        T v{};
        return ReadRaw(addr, &v, sizeof(T)) ? v : fallback;
    }
    template <class T>
    bool Write(uintptr_t addr, const T& value) const {
        return WriteRaw(addr, &value, sizeof(T));
    }

    bool IsOpen() const { return handle_ != nullptr; }
    DWORD Pid() const { return pid_; }
    uintptr_t Base() const { return base_; }
    size_t ModuleSize() const { return moduleSize_; }
    const std::string& VersionFolder() const { return versionFolder_; }  // e.g. version-0123abcd..., may be empty

private:
    HANDLE handle_ = nullptr;
    DWORD pid_ = 0;
    uintptr_t base_ = 0;
    size_t moduleSize_ = 0;
    std::string versionFolder_;
};

// Finds the largest visible top-level window of a process (the Roblox game window).
HWND FindMainWindow(DWORD pid);
