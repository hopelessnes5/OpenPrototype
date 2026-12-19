// Readable behavioural reconstruction of 0x10758D10, the spot-cone
// coefficient refresh in prototypeenginef.dll D331. Image base 0x10000000.
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game.
//
// Evidence extracted from our own Ghidra project on 12 December 2026:
//   research/renderer/evidence/spot_cone.txt     (pseudocode of 0x10758D10,
//     0x10758B20 and 0x10758B50)
//   research/renderer/evidence/spot_cone_asm.txt (instruction check)
// The instructions resolve what the decompiler lost: both decay getters are
// called with ECX = light + 0x108, 0x10758B20 returns the second range and
// 0x10758B50 the primary range. They also confirm the fields +0x120, +0x124,
// +0x174, +0x218, +0x21C, +0x220 and +0x224 and the clearing of bit 0x20.
// Numeric values of the four referenced globals are not present locally, so
// they are supplied by the caller rather than asserted here.
#include "light_fields.cpp"
#include "light_selection.cpp"

#include <cmath>

namespace prototype_research {

struct SpotConeGlobals {
    float angle_scale = 1.0f;     // DAT_10D94CC4
    float angle_offset = 0.0f;    // DAT_10E5E7B4
    float coefficient = 1.0f;     // DAT_10D94FF8
    float range_numerator = 1.0f; // DAT_10D946E0
};

// The four floats at light +0x218.
struct ConeCoefficients {
    float numerator_218 = 0.0f;
    float complement_21c = 0.0f;
    float range_factor_220 = 0.0f;
    float second_range_factor_224 = 0.0f;
};

// 0x10758D10. The original always returns light+0x218; this model fills the
// caller's coefficient object and leaves it untouched when the dirty bit is
// not set. The x87 intermediate precision of the binary is not reproduced;
// near cancellation or a near-zero denominator results may differ materially.
void refresh_spot_cone(LightFieldState& light, const DecayRange& decay,
                       const SpotConeGlobals& globals, ConeCoefficients& out) {
    if ((light.flags_174 & 0x20u) == 0) return;

    const float angle = light.value_120 * globals.angle_scale;
    const float cos_angle = std::cos(angle);
    const float cos_sum = std::cos(light.value_124 + angle + globals.angle_offset);

    out.numerator_218 = globals.coefficient / (cos_sum - cos_angle);
    out.range_factor_220 = globals.range_numerator / (decay.range - decay.second_range);
    out.second_range_factor_224 = out.range_factor_220 * decay.second_range;
    out.complement_21c = 1.0f - out.numerator_218 * cos_angle;

    light.flags_174 &= ~0x20u;
}

} // namespace prototype_research
