// OpenPrototype SDK seed: signature scanning for prototypeenginef.dll.
//
// Research SDK, not a shipped mod. The scanner mirrors the contract used by
// Prototype1-rtx (crates/prototype_rtx/src/engine/pattern_scan.rs): a pattern
// is accepted only when it matches exactly one location; zero matches and
// ambiguous matches are both failures (returned as -1 / -2). Patterns use
// "83 EC 6C ??" notation: hex byte or ?? wildcard. This header has no WinAPI
// or process dependency so the matching logic is unit-testable offline; a
// caller supplies the mapped image bytes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace openprototype {
namespace sdk {

struct Signature {
    std::vector<std::uint8_t> bytes;
    std::vector<bool> masked; // true = byte must match

    std::size_t size() const { return bytes.size(); }
};

// Parse "83 EC 6C ??" into bytes/mask. Returns false on malformed input.
inline bool parse_signature(const std::string& text, Signature& out) {
    out = Signature{};
    std::size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
        if (i >= text.size()) break;
        if (i + 1 >= text.size()) return false;
        if (text[i] == '?' && text[i + 1] == '?') {
            out.bytes.push_back(0);
            out.masked.push_back(false);
            i += 2;
            continue;
        }
        auto hex_digit = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        const int hi = hex_digit(text[i]);
        const int lo = hex_digit(text[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.bytes.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
        out.masked.push_back(true);
        i += 2;
    }
    return !out.bytes.empty();
}

inline bool matches_at(const std::uint8_t* image, std::size_t offset,
                       const Signature& signature) {
    for (std::size_t i = 0; i < signature.size(); ++i) {
        if (signature.masked[i] && image[offset + i] != signature.bytes[i]) return false;
    }
    return true;
}

// Returns the offset of the single match, -1 when there is none and -2 when
// the pattern is ambiguous. Alternatives are accepted only if they agree on
// the same offset (used for per-build signature variants).
inline long find_unique(const std::uint8_t* image, std::size_t image_size,
                        const std::vector<Signature>& alternatives) {
    long found = -1;
    if (image == nullptr || image_size == 0 || alternatives.empty()) return -1;
    for (const Signature& signature : alternatives) {
        if (signature.size() == 0 || signature.size() > image_size) continue;
        const std::size_t last = image_size - signature.size();
        for (std::size_t offset = 0; offset <= last; ++offset) {
            if (!matches_at(image, offset, signature)) continue;
            if (found >= 0 && static_cast<std::size_t>(found) != offset) return -2;
            found = static_cast<long>(offset);
        }
    }
    return found;
}

// Resolve a call at `call_offset` whose rel32 displacement was masked by ??
// in the signature: target = call_offset + 5 + displacement.
inline bool call_target_matches(const std::uint8_t* image, std::size_t call_offset,
                                std::size_t expected_target) {
    if (image == nullptr || call_offset + 5 > static_cast<std::size_t>(-1)) return false;
    const std::int32_t displacement = *reinterpret_cast<const std::int32_t*>(image + call_offset + 1);
    const long target = static_cast<long>(call_offset + 5) + displacement;
    return target >= 0 && static_cast<std::size_t>(target) == expected_target;
}

} // namespace sdk
} // namespace openprototype
