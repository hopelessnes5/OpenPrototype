#include "../light_fields.cpp"
#include <cassert>
#include <limits>
#include <cmath>

using namespace prototype_research;

int main() {
    LightFieldState light{};
    set_color_components(light, {0.25f, 0.5f, 0.75f, 0.125f});
    assert(light.color_c8[3] == 0.125f && light.flags_174 == 0);
    set_vector_d8(light, {1, 2, 3});
    assert(light.vector_d8[2] == 3 && light.flags_174 == 0x1e);
    set_vector_e4(light, {4, 5, 6});
    assert(light.vector_e4[0] == 4 && light.flags_174 == 0x1f);
    set_value_120(light, -1, 2);
    assert(light.value_120 == 0 && light.flags_174 == 0x3f);
    set_value_124(light, 3, 2);
    assert(light.value_124 == 2);
    set_value_124(light, std::numeric_limits<float>::quiet_NaN(), 2);
    assert(std::isnan(light.value_124));
    set_values_194(light, {7, 8, 9});
    assert(light.values_194[1] == 8 && light.flags_174 == 0x3f);
}
