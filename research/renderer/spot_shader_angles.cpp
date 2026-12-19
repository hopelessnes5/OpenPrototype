// Bounded semantic model of shader angle getter 0x10758E50.
// The bound uses ordinary float arithmetic; x87 extended intermediates from
// the original are not reproduced. Unordered comparisons below assume
// masked SIMD invalid exceptions; this is not a runtime ABI layout.
#include <cmath>

namespace prototype_research {

struct SpotShaderAngleInput {
    float value_120;
    float value_124;
};

struct SpotShaderAngleGlobals {
    float upper_111b9080;
    float scale_10d94cc4;
};

// COMISS/Jcc ordering is modeled explicitly: unordered makes JA false at the
// first comparison (select bound), and JBE true at the second (return zero).
inline float get_spot_shader_angle(const SpotShaderAngleInput& input,
                                   const SpotShaderAngleGlobals& globals) {
    const float bound = (globals.upper_111b9080 - input.value_120) *
                        globals.scale_10d94cc4;
    float candidate = bound;
    if (!std::isunordered(bound, input.value_124) && bound > input.value_124)
        candidate = input.value_124;
    if (std::isunordered(candidate, 0.0f) || candidate <= 0.0f)
        return 0.0f;
    return candidate;
}

} // namespace prototype_research
