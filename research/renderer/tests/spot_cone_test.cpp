#include "../spot_cone.cpp"

#include <cassert>
#include <cmath>

using namespace prototype_research;

int main() {
    SpotConeGlobals globals;
    globals.angle_scale = 2.0f;
    globals.angle_offset = 0.0f;
    globals.coefficient = 1.0f;
    globals.range_numerator = 1.0f;

    LightFieldState light{};
    light.value_120 = 0.5f;
    light.value_124 = 0.25f;
    light.flags_174 = 0x20u;

    DecayRange decay{1, 2.0f, 0.5f};
    ConeCoefficients out;
    refresh_spot_cone(light, decay, globals, out);

    const float angle = 0.5f * 2.0f;
    const float cos_angle = std::cos(angle);
    const float cos_sum = std::cos(0.25f + angle);
    assert(std::fabs(out.numerator_218 - 1.0f / (cos_sum - cos_angle)) < 1e-5f);
    assert(std::fabs(out.complement_21c - (1.0f - out.numerator_218 * cos_angle)) < 1e-5f);
    assert(std::fabs(out.range_factor_220 - (1.0f / 1.5f)) < 1e-5f);
    assert(std::fabs(out.second_range_factor_224 - (0.5f / 1.5f)) < 1e-5f);
    assert(light.flags_174 == 0); // dirty bit cleared

    // Without the dirty bit nothing is recomputed and the bit stays clear.
    ConeCoefficients untouched;
    light.flags_174 = 0;
    refresh_spot_cone(light, decay, globals, untouched);
    assert(untouched.numerator_218 == 0.0f && untouched.range_factor_220 == 0.0f);
    assert(light.flags_174 == 0);

    return 0;
}
