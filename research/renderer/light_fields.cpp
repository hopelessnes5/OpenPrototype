// Partial behavioural reconstruction of Light setters, DLL D331.
// Evidence: evidence/light-field-methods.txt and light-state-callers.txt.
// Semantic model only: field names are observations and do not define the
// original ABI, inheritance or memory layout.
#include <array>
#include <cstdint>

namespace prototype_research {
struct LightFieldState {
    std::array<float, 4> color_c8{};
    std::array<float, 3> vector_d8{};
    std::array<float, 3> vector_e4{};
    float value_120{};
    float value_124{};
    std::uint32_t flags_174{};
    std::array<float, 3> values_194{};
};

// 0x107582D0: four consecutive 32-bit fields, with no flag updates.
void set_color_components(LightFieldState& light, const std::array<float, 4>& values) {
    light.color_c8 = values;
}

// 0x10758310 and 0x10758350: copy vectors and set distinct dirty-bit masks.
void set_vector_d8(LightFieldState& light, const std::array<float, 3>& values) {
    light.vector_d8 = values;
    light.flags_174 |= 0x1e;
}

void set_vector_e4(LightFieldState& light, const std::array<float, 3>& values) {
    light.vector_e4 = values;
    light.flags_174 |= 0x1f;
}

// 0x107583C0 / 0x10758410: bounds are separate globals in the binary.
// Supply them explicitly until their exact contents and meaning are verified.
float clamp_observed(float value, float upper) {
    if (value < 0.0f) value = 0.0f;
    if (0.0f <= value - upper) value = upper;
    return value;
}

void set_value_120(LightFieldState& light, float value, float upper) {
    light.value_120 = clamp_observed(value, upper);
    light.flags_174 |= 0x3e;
}

void set_value_124(LightFieldState& light, float value, float upper) {
    light.value_124 = clamp_observed(value, upper);
    light.flags_174 |= 0x3e;
}

// 0x107584F0: only the three observed words are copied.
void set_values_194(LightFieldState& light, const std::array<float, 3>& values) {
    light.values_194 = values;
}
} // namespace prototype_research
