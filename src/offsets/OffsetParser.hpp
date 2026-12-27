#pragma once
// Parser for the offsets dump format:  Class::Field = 0x1c8   (also accepts decimal)
// Lines starting with // or # are comments. Optional pin line:  expected_version = version-xxxxxxxx
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

struct ParsedOffsets {
    std::map<std::string, uint64_t> values;
    std::string expectedVersion;       // empty = not pinned
    std::vector<std::string> errors;   // malformed lines
};

namespace detail {
inline std::string_view Trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}
inline bool ParseNumber(std::string_view s, uint64_t& out) {
    s = Trim(s);
    if (s.empty()) return false;
    int base = 10;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s.remove_prefix(2);
    }
    uint64_t v = 0;
    for (char c : s) {
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') d = 10 + (c - 'a');
        else if (base == 16 && c >= 'A' && c <= 'F') d = 10 + (c - 'A');
        else return false;
        if (v > (UINT64_MAX - static_cast<uint64_t>(d)) / static_cast<uint64_t>(base)) return false;
        v = v * static_cast<uint64_t>(base) + static_cast<uint64_t>(d);
    }
    out = v;
    return true;
}
}  // namespace detail

inline ParsedOffsets ParseOffsets(std::string_view text) {
    ParsedOffsets r;
    size_t pos = 0;
    int lineNo = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string_view::npos) nl = text.size();
        std::string_view line = detail::Trim(text.substr(pos, nl - pos));
        pos = nl + 1;
        ++lineNo;
        if (line.empty() || line.rfind("//", 0) == 0 || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            r.errors.push_back("line " + std::to_string(lineNo) + ": no '='");
            continue;
        }
        std::string_view key = detail::Trim(line.substr(0, eq));
        std::string_view val = detail::Trim(line.substr(eq + 1));
        if (key == "expected_version") {
            r.expectedVersion = std::string(val);
            continue;
        }
        uint64_t n = 0;
        if (key.find("::") == std::string_view::npos || !detail::ParseNumber(val, n)) {
            r.errors.push_back("line " + std::to_string(lineNo) + ": bad entry");
            continue;
        }
        r.values[std::string(key)] = n;
    }
    return r;
}
