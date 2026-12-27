#include "Game.hpp"

#include <windows.h>

#include <algorithm>
#include <cstring>

namespace {
constexpr size_t kMaxChildren = 8192;
constexpr size_t kMaxStringLen = 128;

bool PrintableUtf8(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s)
        if (c < 0x20 || c == 0x7f) return false;
    return true;
}
}  // namespace

void Game::Reset() {
    rootsOk_ = false;
    dataModel_ = workspace_ = playersSvc_ = lighting_ = 0;
    lastResolveTick_ = 0;
    classCache_.clear();
    nameCache_.clear();
    humanoidCache_.clear();
    snap_ = Snapshot{};
    stringModeInline_ = stringModePtr_ = 0;
    stringModeInfo_ = "none read yet";
}

uintptr_t Game::ReadPtr(uintptr_t addr) const {
    uint64_t v = 0;
    if (!proc_.Read(addr, v) || !PlausiblePointer(v)) return 0;
    return static_cast<uintptr_t>(v);
}

// MSVC std::string layout: [0x00] union{char buf[16]; char* ptr}, [0x10] size, [0x18] capacity.
bool Game::ReadStdStringAt(uintptr_t addr, std::string& out) const {
    uint8_t raw[0x20];
    if (!proc_.ReadRaw(addr, raw, sizeof(raw))) return false;
    uint64_t size = 0, cap = 0;
    std::memcpy(&size, raw + 0x10, 8);
    std::memcpy(&cap, raw + 0x18, 8);
    if (size == 0 || size > kMaxStringLen || size > cap) return false;
    std::string tmp;
    if (cap >= 16) {
        uint64_t p = 0;
        std::memcpy(&p, raw, 8);
        if (!PlausiblePointer(p)) return false;
        tmp.resize(static_cast<size_t>(size));
        if (!proc_.ReadRaw(static_cast<uintptr_t>(p), tmp.data(), tmp.size())) return false;
    } else {
        tmp.assign(reinterpret_cast<const char*>(raw), static_cast<size_t>(size));
    }
    if (!PrintableUtf8(tmp)) return false;
    out = std::move(tmp);
    return true;
}

// The dump does not say whether a string field holds the std::string itself or a pointer to it,
// so both layouts are tried and only a plausible printable result is accepted.
// Which layout won is counted and shown in the Settings tab so it can be confirmed in ReClass.
bool Game::ReadRobloxString(uintptr_t addr, std::string& out) {
    if (ReadStdStringAt(addr, out)) {
        ++stringModeInline_;
    } else {
        const uintptr_t p = ReadPtr(addr);
        if (!p || !ReadStdStringAt(p, out)) return false;
        ++stringModePtr_;
    }
    stringModeInfo_ = "inline x" + std::to_string(stringModeInline_) + ", via pointer x" + std::to_string(stringModePtr_);
    return true;
}

std::string Game::ClassNameOf(uintptr_t inst) {
    const uintptr_t desc = ReadPtr(inst + off_.Instance_ClassDescriptor);
    if (!desc) return {};
    if (auto it = classCache_.find(desc); it != classCache_.end()) return it->second;
    std::string s;
    if (!ReadRobloxString(desc + off_.Instance_ClassName, s)) return {};
    classCache_.emplace(desc, s);
    return s;
}

// Children vector element = 16 bytes (shared_ptr: object pointer + control block).
bool Game::Children(uintptr_t inst, std::vector<uintptr_t>& out) const {
    out.clear();
    const uintptr_t vec = ReadPtr(inst + off_.Instance_ChildrenStart);
    if (!vec) return false;
    uint64_t b = 0, e = 0;
    if (!proc_.Read(vec, b) || !proc_.Read(vec + off_.Instance_ChildrenEnd, e)) return false;
    if (b == e) return true;
    if (!PlausiblePointer(b) || e < b) return false;
    const uint64_t bytes = e - b;
    if (bytes % 16 != 0 || bytes / 16 > kMaxChildren) return false;
    std::vector<uint64_t> raw(static_cast<size_t>(bytes / 8));
    if (!proc_.ReadRaw(static_cast<uintptr_t>(b), raw.data(), static_cast<size_t>(bytes))) return false;
    for (size_t i = 0; i < raw.size(); i += 2)
        if (PlausiblePointer(raw[i])) out.push_back(static_cast<uintptr_t>(raw[i]));
    return true;
}

uintptr_t Game::FindChildByClass(uintptr_t inst, const std::string& cls) {
    std::vector<uintptr_t> kids;
    if (!Children(inst, kids)) return 0;
    for (uintptr_t k : kids)
        if (ClassNameOf(k) == cls) return k;
    return 0;
}

uintptr_t Game::HumanoidOf(uintptr_t character) {
    if (auto it = humanoidCache_.find(character); it != humanoidCache_.end()) {
        if (ClassNameOf(it->second) == "Humanoid") return it->second;
        humanoidCache_.erase(it);
    }
    const uintptr_t h = FindChildByClass(character, "Humanoid");
    if (h) humanoidCache_[character] = h;
    return h;
}

bool Game::ResolveRoots() {
    rootsOk_ = false;
    if (!StaticOffsetInRange(off_.FakeDataModel_Pointer) || !StaticOffsetInRange(off_.VisualEngine_Pointer)) {
        resolveStatus_ = "static pointer RVA outside module image: offsets do not match this build";
        return false;
    }
    const uintptr_t fake = ReadPtr(proc_.Base() + off_.FakeDataModel_Pointer);
    if (!fake) {
        resolveStatus_ = "FakeDataModel pointer is null/invalid (wrong build or not in a game yet)";
        return false;
    }
    const uintptr_t dm = ReadPtr(fake + off_.FakeDataModel_RealDataModel);
    if (!dm) {
        resolveStatus_ = "RealDataModel pointer invalid";
        return false;
    }
    // Independent cross-check: the VisualEngine holds its own pointer to the same FakeDataModel.
    const uintptr_t ve = ReadPtr(proc_.Base() + off_.VisualEngine_Pointer);
    crossCheckOk_ = ve && ReadPtr(ve + off_.VisualEngine_FakeDataModel) == fake;

    classCache_.clear();
    if (ClassNameOf(dm) != "DataModel") {
        resolveStatus_ = "DataModel class name check failed (ClassDescriptor/ClassName offsets or DataModel pointer wrong)";
        return false;
    }
    const uintptr_t ws = ReadPtr(dm + off_.DataModel_Workspace);
    if (!ws || ClassNameOf(ws) != "Workspace") {
        resolveStatus_ = "DataModel::Workspace check failed";
        return false;
    }
    const uintptr_t players = FindChildByClass(dm, "Players");
    if (!players) {
        resolveStatus_ = "Players service not found (Instance children offsets wrong, or game still loading)";
        return false;
    }
    dataModel_ = dm;
    workspace_ = ws;
    playersSvc_ = players;
    lighting_ = FindChildByClass(dm, "Lighting");  // optional; World tab features need it
    nameCache_.clear();
    humanoidCache_.clear();
    rootsOk_ = true;
    resolveStatus_ = "ok";
    return true;
}

const Snapshot& Game::Update(Vec2 fallbackViewport) {
    Snapshot& s = snap_;
    s.valid = false;
    s.players.clear();
    s.localIndex = -1;
    s.viewOk = false;

    if (!proc_.Alive()) {
        s.status = "Roblox exited";
        rootsOk_ = false;
        return s;
    }

    // Detect place change / teleport cheaply: the real DataModel pointer moves.
    const uintptr_t fake = ReadPtr(proc_.Base() + off_.FakeDataModel_Pointer);
    const uintptr_t dmNow = fake ? ReadPtr(fake + off_.FakeDataModel_RealDataModel) : 0;
    if (rootsOk_ && dmNow != dataModel_) rootsOk_ = false;

    if (!rootsOk_) {
        const unsigned long long now = GetTickCount64();
        if (now - lastResolveTick_ < 1000) {
            s.status = resolveStatus_;
            return s;
        }
        lastResolveTick_ = now;
        if (!ResolveRoots()) {
            s.status = resolveStatus_;
            return s;
        }
    }

    s.dataModel = dataModel_;
    s.workspace = workspace_;
    s.playersService = playersSvc_;
    s.lighting = lighting_;
    s.placeId = proc_.ReadOr<int64_t>(dataModel_ + off_.DataModel_PlaceId, 0);
    s.camera = ReadPtr(workspace_ + off_.Workspace_CurrentCamera);
    s.world = ReadPtr(workspace_ + off_.Workspace_World);
    s.localPlayer = ReadPtr(playersSvc_ + off_.Player_LocalPlayer);

    // View matrix + viewport
    const uintptr_t ve = ReadPtr(proc_.Base() + off_.VisualEngine_Pointer);
    if (ve && proc_.ReadRaw(ve + off_.VisualEngine_ViewMatrix, s.view, sizeof(s.view)))
        s.viewOk = ViewMatrixPlausible(s.view);
    Vec2 dim{};
    if (ve && proc_.Read(ve + off_.VisualEngine_Dimensions, dim) && dim.x >= 100.f && dim.x <= 16384.f &&
        dim.y >= 100.f && dim.y <= 16384.f)
        s.viewport = dim;
    else
        s.viewport = fallbackViewport;
    if (s.camera) {
        Vec3 cp;
        if (proc_.Read(s.camera + off_.Camera_Position, cp) && IsFiniteV(cp)) s.cameraPos = cp;
    }

    // Players
    std::vector<uintptr_t> kids;
    if (!Children(playersSvc_, kids)) {
        s.status = "Players children unreadable";
        rootsOk_ = false;
        return s;
    }
    const unsigned long long now = GetTickCount64();
    for (uintptr_t pl : kids) {
        if (ClassNameOf(pl) != "Player") continue;
        PlayerInfo info;
        info.player = pl;
        info.isLocal = (pl == s.localPlayer);
        info.team = ReadPtr(pl + off_.Player_Team);

        auto nit = nameCache_.find(pl);
        if (nit == nameCache_.end() || now - nit->second.tick > 5000) {
            std::string nm;
            if (!ReadRobloxString(pl + off_.Player_DisplayName, nm)) nm = nit != nameCache_.end() ? nit->second.name : "Player";
            nameCache_[pl] = {nm, now};
            info.name = nm;
        } else {
            info.name = nit->second.name;
        }

        info.character = ReadPtr(pl + off_.Player_ModelInstance);
        if (!info.character) {
            if (info.isLocal) {
                s.localIndex = static_cast<int>(s.players.size());
                s.players.push_back(std::move(info));
            }
            continue;
        }
        info.humanoid = HumanoidOf(info.character);
        if (info.humanoid) {
            info.rootPart = ReadPtr(info.humanoid + off_.Humanoid_HumanoidRootPart);
            info.health = proc_.ReadOr<float>(info.humanoid + off_.Humanoid_Health, 0.f);
            info.maxHealth = proc_.ReadOr<float>(info.humanoid + off_.Humanoid_MaxHealth, 0.f);
            if (!IsFiniteF(info.health)) info.health = 0.f;
            if (!IsFiniteF(info.maxHealth)) info.maxHealth = 0.f;
        }
        if (info.rootPart) {
            info.rootPrimitive = ReadPtr(info.rootPart + off_.BasePart_Primitive);
            Vec3 p;
            if (info.rootPrimitive && proc_.Read(info.rootPrimitive + off_.Primitive_Position, p) && IsFiniteV(p))
                info.pos = p;
            else
                info.rootPrimitive = 0;  // unusable this frame
        }
        if (info.isLocal) s.localIndex = static_cast<int>(s.players.size());
        s.players.push_back(std::move(info));
    }

    // Drop stale cache entries (players that left / characters that were destroyed).
    if (nameCache_.size() > 256) nameCache_.clear();
    if (humanoidCache_.size() > 512) humanoidCache_.clear();

    s.valid = true;
    s.status = "ok";
    return s;
}
