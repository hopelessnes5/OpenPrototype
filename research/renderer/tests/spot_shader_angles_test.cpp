#include "../spot_shader_angles.cpp"

#include <cassert>
#include <cmath>
#include <limits>

using namespace prototype_research;

int main() {
    const SpotShaderAngleGlobals globals{10.0f, 2.0f};
    assert(get_spot_shader_angle({2.0f, 20.0f}, globals) == 16.0f); // finite bound
    assert(get_spot_shader_angle({2.0f, 5.0f}, globals) == 5.0f);  // upper input clamp
    assert(get_spot_shader_angle({10.0f, 5.0f}, globals) == 0.0f); // lower clamp
    assert(get_spot_shader_angle({2.5f, 15.0f}, globals) == 15.0f); // equality

    const float nan = std::numeric_limits<float>::quiet_NaN();
    assert(get_spot_shader_angle({2.0f, nan}, globals) == 16.0f); // first COMISS unordered
    assert(get_spot_shader_angle({nan, 5.0f}, globals) == 0.0f); // second COMISS unordered
    return 0;
}
