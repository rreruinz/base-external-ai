#pragma once
// Offsets used by this tool. Defaults are transcribed from the "dumped by @kqrara" Offsets.txt
// supplied by the user. The dump carries NO build/version header, so which Roblox build these
// belong to is UNKNOWN. Pin one by putting   expected_version = version-xxxxxxxxxxxxxxxx
// into offsets.txt next to the exe (folder name under ...\Roblox\Versions\).
//
// Kinds:
//   Static pointers (*_Pointer) are RVAs from the RobloxPlayerBeta.exe image base.
//   Everything else is a field offset from the object it belongs to.
// Any entry can be overridden at runtime by offsets.txt (same "Class::Field = 0x.." format),
// so a fresh dump works without rebuilding.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// X(Class, Field, Default)
#define AZ_OFFSET_LIST(X)                  \
    X(FakeDataModel, Pointer, 0x93ead30)   \
    X(FakeDataModel, RealDataModel, 0x1f8) \
    X(VisualEngine, Pointer, 0x8e87878)    \
    X(VisualEngine, FakeDataModel, 0xaf0)  \
    X(VisualEngine, Dimensions, 0xb10)     \
    X(VisualEngine, ViewMatrix, 0x1b0)     \
    X(DataModel, Workspace, 0x168)         \
    X(DataModel, PlaceId, 0x1a8)           \
    X(Instance, ChildrenStart, 0x70)       \
    X(Instance, ChildrenEnd, 0x8)          \
    X(Instance, ClassDescriptor, 0x18)     \
    X(Instance, ClassName, 0x8)            \
    X(Player, LocalPlayer, 0x118)          \
    X(Player, ModelInstance, 0x2d0)        \
    X(Player, DisplayName, 0x120)          \
    X(Player, Team, 0x310)                 \
    X(Humanoid, Health, 0x184)             \
    X(Humanoid, MaxHealth, 0x1a0)          \
    X(Humanoid, Walkspeed, 0x1c8)          \
    X(Humanoid, WalkspeedCheck, 0x39c)     \
    X(Humanoid, JumpPower, 0x19c)          \
    X(Humanoid, UseJumpPower, 0x1d9)       \
    X(Humanoid, Jump, 0x1d4)               \
    X(Humanoid, HumanoidRootPart, 0x460)   \
    X(BasePart, Primitive, 0x178)          \
    X(Primitive, Position, 0xd4)           \
    X(Primitive, AssemblyLinearVelocity, 0xe0) \
    X(Workspace, CurrentCamera, 0x4d0)     \
    X(Workspace, World, 0x430)             \
    X(World, Gravity, 0x298)               \
    X(Camera, FieldOfView, 0x128)          \
    X(Camera, Position, 0xe4)              \
    X(Lighting, Brightness, 0x104)         \
    X(Lighting, FogEnd, 0x118)             \
    X(Lighting, GlobalShadows, 0x134)

struct OffsetTable {
#define AZ_X(C, F, V) uint64_t C##_##F = V;
    AZ_OFFSET_LIST(AZ_X)
#undef AZ_X
    std::string expectedVersion;  // empty = build not pinned
};

struct OffsetLoadReport {
    int applied = 0;
    std::vector<std::string> unknownKeys;  // present in file, not used by this tool (informational)
    std::vector<std::string> parseErrors;
    bool fileFound = false;
};

// Loads <exe dir>\offsets.txt over the compiled-in defaults. Implemented in Offsets.cpp.
OffsetLoadReport LoadOffsetOverrides(OffsetTable& table, const std::filesystem::path& path);
// Applies already-parsed values (used by the loader and by tests).
struct ParsedOffsets;
int ApplyParsed(OffsetTable& table, const ParsedOffsets& parsed, std::vector<std::string>* unknown);
