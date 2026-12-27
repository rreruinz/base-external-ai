#include "Offsets.hpp"

#include <fstream>
#include <set>
#include <sstream>

#include "OffsetParser.hpp"

int ApplyParsed(OffsetTable& table, const ParsedOffsets& parsed, std::vector<std::string>* unknown) {
    int applied = 0;
    std::set<std::string> known;
#define AZ_X(C, F, V)                                  \
    known.insert(#C "::" #F);                          \
    if (auto it = parsed.values.find(#C "::" #F); it != parsed.values.end()) { \
        table.C##_##F = it->second;                    \
        ++applied;                                     \
    }
    AZ_OFFSET_LIST(AZ_X)
#undef AZ_X
    if (!parsed.expectedVersion.empty()) table.expectedVersion = parsed.expectedVersion;
    if (unknown)
        for (const auto& kv : parsed.values)
            if (!known.count(kv.first)) unknown->push_back(kv.first);
    return applied;
}

OffsetLoadReport LoadOffsetOverrides(OffsetTable& table, const std::filesystem::path& path) {
    OffsetLoadReport rep;
    std::ifstream f(path, std::ios::binary);
    if (!f) return rep;
    rep.fileFound = true;
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string text = ss.str();
    const ParsedOffsets parsed = ParseOffsets(text);
    rep.parseErrors = parsed.errors;
    // Unknown keys are normal when the whole dump is dropped in; keep only the count-worthy list.
    rep.applied = ApplyParsed(table, parsed, &rep.unknownKeys);
    return rep;
}
