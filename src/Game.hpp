#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "Memory.hpp"
#include "Offsets.hpp"
#include "Types.hpp"

// Walks the Roblox instance tree and produces one Snapshot per frame.
// Every offset-dependent step is validated (class names, pointer plausibility, cross-checks),
// and the first failing step is reported in Snapshot::status so a wrong offset is visible, not silent.
class Game {
public:
    Game(const Process& proc, const OffsetTable& offsets) : proc_(proc), off_(offsets) {}

    void Reset();                           // drop caches (call after attach / on target change)
    const Snapshot& Update(Vec2 fallbackViewport);

    const OffsetTable& Offsets() const { return off_; }
    const std::string& StringModeInfo() const { return stringModeInfo_; }
    bool CrossCheckOk() const { return crossCheckOk_; }

private:
    bool ResolveRoots();
    std::string ClassNameOf(uintptr_t inst);
    bool ReadRobloxString(uintptr_t addr, std::string& out);
    bool ReadStdStringAt(uintptr_t addr, std::string& out) const;
    bool Children(uintptr_t inst, std::vector<uintptr_t>& out) const;
    uintptr_t FindChildByClass(uintptr_t inst, const std::string& cls);
    uintptr_t HumanoidOf(uintptr_t character);
    uintptr_t ReadPtr(uintptr_t addr) const;
    bool StaticOffsetInRange(uint64_t rva) const { return rva != 0 && rva + 8 <= proc_.ModuleSize(); }

    const Process& proc_;
    const OffsetTable& off_;
    Snapshot snap_;

    // resolved roots
    bool rootsOk_ = false;
    uintptr_t dataModel_ = 0, workspace_ = 0, playersSvc_ = 0, lighting_ = 0;
    unsigned long long lastResolveTick_ = 0;
    std::string resolveStatus_ = "not resolved yet";
    bool crossCheckOk_ = false;

    // caches
    std::unordered_map<uintptr_t, std::string> classCache_;  // ClassDescriptor -> class name
    struct NameEntry {
        std::string name;
        unsigned long long tick = 0;
    };
    std::unordered_map<uintptr_t, NameEntry> nameCache_;  // Player -> display name
    std::unordered_map<uintptr_t, uintptr_t> humanoidCache_;  // character -> humanoid
    std::string stringModeInfo_ = "none read yet";
    int stringModeInline_ = 0, stringModePtr_ = 0;
};
