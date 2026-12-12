// Readable behavioural reconstruction of the two light-collection passes
// prototypeenginef.dll D331:
//   0x107565C0  collect from the owner's array at +0x18/+0x1C
//   0x10756630  call the first pass, then collect from +0x08/+0x0C
//   0x107582C0  read the enable byte at light +0x158
// Image base 0x10000000. Research model only: not the original source, not an
// ABI overlay and not code for injection into the game.
//
// Evidence: research/renderer/evidence/light-helpers.txt and light-sort.txt,
// with instruction confirmation in evidence/light-list-asm.txt and in the
// freshly extracted evidence/collect_lights*.txt. The instructions show:
// the first pass reads owner +0x18/+0x1C, the second reads +0x08/+0x0C,
// the output header has begin/end/capacity at +0/+4/+8, and a full output
// returns (end - begin) >> 2, i.e. the current count.
#include "light_selection.cpp"

#include <cstddef>
#include <vector>

namespace prototype_research {

// A fixed-capacity begin/end/capacity header. `end` is modelled as an index
// from the fixed begin, matching (end - begin) >> 2 in the instructions.
struct LightArray {
    std::vector<const Light*> data;
    std::size_t end = 0;
    std::size_t capacity = 0;

    std::size_t count() const { return end; }
};

LightArray make_light_array(std::size_t capacity) {
    LightArray array;
    array.data.resize(capacity, nullptr);
    array.capacity = capacity;
    return array;
}

struct LightOwner {
    std::vector<const Light*> at_18; // owner +0x18 .. +0x1C
    std::vector<const Light*> at_08; // owner +0x08 .. +0x0C
};

// 0x107582C0: read byte +0x158. null is treated as disabled here so that a
// malformed model input cannot crash; the game passes real Light pointers.
bool is_light_enabled(const Light* light) {
    return light != nullptr && light->flag_158;
}

// The two passes share this loop. On a full output the binary returns the
// current count immediately, so an already-full array stops the pass even if
// the next light would have been accepted. The compiler's null-end check is
// omitted: every caller in the observed code supplies an allocated array.
std::size_t append_enabled_lights(const std::vector<const Light*>& source,
                                  LightArray& output) {
    std::size_t accepted = 0;
    for (const Light* light : source) {
        if (!is_light_enabled(light)) continue;
        if (output.end == output.capacity) return output.end;
        if (output.end < output.capacity) output.data[output.end] = light;
        ++output.end;
        ++accepted;
    }
    return accepted;
}

// 0x107565C0. The return value counts only the lights appended by this pass,
// unless the array was full, in which case it is the current count.
std::size_t collect_from_at_18(const LightOwner& owner, LightArray& output) {
    return append_enabled_lights(owner.at_18, output);
}

// 0x10756630. The first pass is called with the same output header; the
// return value of this function counts only the second pass.
std::size_t collect_from_at_08(const LightOwner& owner, LightArray& output) {
    collect_from_at_18(owner, output);
    return append_enabled_lights(owner.at_08, output);
}

} // namespace prototype_research
