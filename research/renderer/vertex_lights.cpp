// Readable behavioural reconstruction of the two vertex-light upload
// functions of prototypeenginef.dll D331:
//   0x10718170  LightSelection::UploadVertexLights
//   0x10717C60  LightSelection::UploadLight
// Image base 0x10000000. Research model, not the original source, not an ABI
// overlay and not code for injection into the game.
//
// Evidence extracted from our own Ghidra project on 12 December 2026:
//   research/renderer/evidence/vertex_lights.txt       (both functions,
//     plus std::_Push_heap at 0x10717BB0 in the same file)
//   research/renderer/evidence/vertex_light_scales.txt (0x10717990, 0x107179D0,
//     0x10717950)
// The constant-slot addresses and the names of the roles agree with the
// external reconstruction prototype_decomp/src/code/pure3d/lightselection.cpp,
// but no code was copied from it. Static initialization in our DLL holds
// 1.00000001e-7 in DAT_10E5BC50 and 1.0 in DAT_10D946E0; runtime values were
// not read. The tests pass them explicitly rather than relying on defaults.
#include "light_selection.cpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace prototype_research {

// The original keeps two arrays of ConstantSlot objects. Their index fields
// live in the globals listed below; the numeric indices are not visible in
// the decompilation, so these are symbolic placeholders for the ten slots.
enum ConstantIndex : int {
    position_0 = 0, // DAT_11280D9C
    position_1 = 1, // DAT_11280A8C
    position_2 = 2, // DAT_11280FA4
    position_3 = 3, // DAT_11281244
    position_4 = 4, // DAT_11281264
    color_0 = 5,    // DAT_11280D8C
    color_1 = 6,    // DAT_11280CD8
    color_2 = 7,    // DAT_11280CF0
    color_3 = 8,    // DAT_11280C20
    color_4 = 9,    // DAT_11280E80
};

constexpr std::array<int, 5> position_indices{position_0, position_1, position_2, position_3, position_4};
constexpr std::array<int, 5> color_indices{color_0, color_1, color_2, color_3, color_4};

// Stands in for the pddi base context at DAT_1127F354: a table of float4
// constants and a dirty word at +0x14C. Every constant write sets bit 0x10.
struct ConstantBank {
    std::array<Vec4, 10> values{};
    std::uint32_t flags = 0;

    void write(int index, const Vec4& value) {
        values[static_cast<std::size_t>(index)] = value;
        flags |= 0x10;
    }
};

// Values of two globals that the extracted code reads but does not define.
struct UploadGlobals {
    float initial_position_w = 1.0000000116860974e-07f; // DAT_10E5BC50 static init
    float global_one = 1.0f;                            // DAT_10D946E0; also the default intensity scale
};

// The fourth position component is the inverse squared range for a bounded
// light. 0x10717C60 calls GetKind (0x10758B10) and, when it is non-zero,
// calls GetRange (0x10758B50) twice.
float position_w(const Light& light, const UploadGlobals& globals) {
    if (has_unlimited_decay(light)) return globals.initial_position_w;
    const float range = light.decay->range;
    return 1.0f / (range * range);
}

// Reconstruction of 0x10717C60. A null light clears both constant slots in
// the given hardware slot; otherwise the light's position and colour are
// multiplied by the intensity scale selected by 0x107179D0.
void upload_light(const Light* light, unsigned int slot, int scale_mode,
                  ConstantBank& constants, const UploadGlobals& globals = {}) {
    // The binary indexes its two five-element arrays without a bounds check.
    // This guard exists only to keep the model safe for unexpected inputs.
    if (slot >= 5) return;

    const int position_index = position_indices[slot];
    const int color_index = color_indices[slot];

    if (light == nullptr) {
        constants.write(position_index, {0.0f, 0.0f, 0.0f, 0.0f});
        constants.write(color_index, {0.0f, 0.0f, 0.0f, 0.0f});
        return;
    }

    const Vec3& place = light->position;
    const float w = position_w(*light, globals);
    const float scale = intensity_scale(*light, scale_mode, globals.global_one);
    const Vec4& colour = light->color;

    constants.write(position_index, {place.x, place.y, place.z, w});
    constants.write(color_index, {colour.x * colour.w * scale,
                                  colour.y * colour.w * scale,
                                  colour.z * colour.w * scale,
                                  globals.global_one});
}

// Reconstruction of 0x10718170. All five slots are cleared first. When the
// selection mode is non-zero, at most five nearest vertex lights are uploaded;
// the original passes scale mode 0 to every call.
void upload_vertex_lights(const LightList& vertex, bool mode_enabled,
                          ConstantBank& constants,
                          const UploadGlobals& globals = {}) {
    for (unsigned int slot = 0; slot < 5; ++slot) {
        upload_light(nullptr, slot, 0, constants, globals);
    }
    if (!mode_enabled) return;

    const std::size_t count = std::min<std::size_t>(vertex.entries.size(), 5);
    for (std::size_t slot = 0; slot < count; ++slot) {
        upload_light(vertex.entries[slot], static_cast<unsigned int>(slot), 0, constants, globals);
    }
}

} // namespace prototype_research
