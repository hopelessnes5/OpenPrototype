// Readable behavioural reconstruction of the visibility worker at 0x107283A0
// in prototypeenginef.dll D331. Image base 0x10000000.
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game.
//
// Evidence extracted from our own Ghidra project on 12 December 2026:
//   research/renderer/evidence/visibility_frustum.txt     (decompiled function)
//   research/renderer/evidence/visibility_frustum_asm.txt (instruction check)
// Instructions confirm: object count at +0x14, bounds array at +0x10 with a
// 0x18-byte stride (the 0x300 byte step covers 32 bounds), planes at +0x18
// with a 16-byte stride (LEA +0x1C then [-1]), plane count at +0xA8 and the
// minimum size at +0xAC. The name comes from an external reconstruction; our
// instructions only establish the offset.
#include "light_selection.cpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace prototype_research {

// Six floats in 24 bytes: min x/y/z followed by max x/y/z. The order was
// read from the MOVSS offsets in 0x10728439..0x10728475.
struct Bounds {
    float min_x, min_y, min_z;
    float max_x, max_y, max_z;
};

// Four floats in 16 bytes: normal x/y/z and a distance. The code starts at
// +0x1C and reads the first component with [-1], so the plane array begins
// at +0x18.
struct FrustumPlane {
    Vec3 normal;
    float distance;
};

struct VisibilityTask {
    std::vector<std::uint32_t> input_mask;  // +0x08
    std::vector<std::uint32_t> output_mask; // +0x0C
    const Bounds* bounds = nullptr;         // +0x10, 0x18 bytes per object
    std::uint32_t object_count = 0;         // +0x14
    const FrustumPlane* planes = nullptr;   // +0x18, 16 bytes per plane
    std::uint32_t plane_count = 0;          // +0xA8
    float minimum_size = 0.0f;              // +0xAC
};

// Static initialization in our DLL holds 12.0 in DAT_10DEA5C8 and -0.0 in
// DAT_10D94664; runtime values were not read. The names size_factor and
// plane_offset, and the name minimumSize for +0xAC, come from the external
// reconstruction prototype_decomp. The tests pass the values explicitly.
struct VisibilityGlobals {
    float size_factor = 12.0f;   // DAT_10DEA5C8
    float plane_offset = -0.0f;  // DAT_10D94664
};

// The word count expression in the binary is
// (((object_count + 7) >> 3) + 3) >> 2, i.e. ceil(object_count / 32).
constexpr std::size_t mask_word_count(std::uint32_t object_count) {
    return (((static_cast<std::size_t>(object_count) + 7u) >> 3) + 3u) >> 2;
}

// Reconstruction of 0x107283A0. For every set bit of the input mask the
// worker checks the object's bounds, a minimum-size test and all frustum
// planes; accepted objects are written into the corresponding output word.
// A rejected plane or an invalid box only clears that object's bit.
void cull_visibility(VisibilityTask& task, const VisibilityGlobals& globals) {
    const std::size_t words = mask_word_count(task.object_count);
    task.output_mask.assign(words, 0);

    for (std::size_t word = 0; word < words; ++word) {
        const std::uint32_t candidates = word < task.input_mask.size() ? task.input_mask[word] : 0u;
        std::uint32_t accepted = 0;

        for (unsigned bit = 0; bit < 32; ++bit) {
            const std::uint32_t object = static_cast<std::uint32_t>(word * 32 + bit);
            if (object >= task.object_count) break;
            const std::uint32_t flag = 1u << bit;
            if ((candidates & flag) == 0) continue;
            if (task.bounds == nullptr) continue;

            const Bounds& box = task.bounds[object];
            if (!(box.min_x <= box.max_x && box.min_y <= box.max_y && box.min_z <= box.max_z)) {
                continue;
            }

            const float dx = box.max_x - box.min_x;
            const float dy = box.max_y - box.min_y;
            const float dz = box.max_z - box.min_z;
            const float limit = task.minimum_size * task.minimum_size * globals.size_factor;
            if (limit > dx * dx + dy * dy + dz * dz) continue;

            bool inside = true;
            for (std::uint32_t plane_index = 0; plane_index < task.plane_count; ++plane_index) {
                if (task.planes == nullptr) break;
                const FrustumPlane& plane = task.planes[plane_index];
                // The binary picks the far corner for a negative component
                // and the near corner otherwise.
                const float corner_x = plane.normal.x < 0.0f ? box.max_x : box.min_x;
                const float corner_y = plane.normal.y < 0.0f ? box.max_y : box.min_y;
                const float corner_z = plane.normal.z < 0.0f ? box.max_z : box.min_z;
                const float distance = plane.normal.x * corner_x +
                                       plane.normal.y * corner_y +
                                       plane.normal.z * corner_z;
                if (globals.plane_offset - plane.distance < distance) {
                    inside = false;
                    break;
                }
            }
            if (inside) accepted |= flag;
        }
        task.output_mask[word] = accepted;
    }
}

} // namespace prototype_research
