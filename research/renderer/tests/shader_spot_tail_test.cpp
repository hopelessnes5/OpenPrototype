#include "../shader_spot_tail.cpp"

#include <cassert>
#include <cmath>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingSpot : SpotShaderServices {
    std::vector<std::string> calls;
    bool shadow = false;
    float angle_a = 0.5f;
    float angle_b = 0.25f;
    float range = 2.0f;

    float angle_120() override { return angle_a; }
    float derived_angle() override { return angle_b; }
    float cone_range() override { return range; }
    bool has_shadow() override { return shadow; }
    std::uint32_t shadow_word() override { return 0x77u; }
    void mark_dirty(std::uint32_t bit) override {
        calls.push_back("dirty:" + std::to_string(bit));
    }
    void write_constant(std::uint32_t index, const Vec4& v) override {
        calls.push_back(std::to_string(index) + "=" + std::to_string(v.x) + "," +
                        std::to_string(v.y) + "," + std::to_string(v.z) + "," +
                        std::to_string(v.w));
    }
    void bind_shadow_texture(std::uint32_t word) override {
        calls.push_back("shadow:" + std::to_string(word));
    }
    void set_shadow_flag(bool value) override {
        calls.push_back("flag:" + std::to_string(value));
    }
    void build_matrices() override { calls.push_back("matrices"); }
    std::string joined() const {
        std::string all;
        for (const std::string& call : calls) all += call + ";";
        return all;
    }
};

int main() {
    SpotShaderGlobals globals;
    globals.angle_scale = 2.0f;
    globals.coefficient = 1.0f;
    globals.angle_offset = 0.5f;
    RecordingSpot services;
    services.shadow = true;

    upload_spot_shader_constants(LightType::spot, 20, 21, globals, services);
    const std::string joined = services.joined();
    const float scaled = 0.5f * 2.0f;
    const float cos_scaled = std::cos(scaled);
    const float angle2 = 0.25f + scaled + 0.5f;
    const float cos2 = std::cos(angle2);
    const float cone_a = 1.0f / (cos2 - cos_scaled);
    const float cone_b = 1.0f - cone_a * cos_scaled;
    assert(joined.find("20=" + std::to_string(cone_a) + "," + std::to_string(cone_b) +
                       ",2.000000," + std::to_string(cos2) + ";") != std::string::npos);
    assert(joined.find("21=1.500000," + std::to_string(angle2) + "," +
                       std::to_string(std::sin(angle2)) + "," + std::to_string(cos2) + ";") !=
           std::string::npos);
    assert(joined.find("matrices;") != std::string::npos);
    assert(joined.find("shadow:119;") != std::string::npos);
    assert(joined.find("flag:1;") != std::string::npos);

    // Non-spot lights clear both constant groups and all shadow state; the
    // matrix builder is not called.
    services.calls.clear();
    upload_spot_shader_constants(LightType::point, 20, 21, globals, services);
    const std::string cleared = services.joined();
    assert(cleared.find("20=0.000000,0.000000,0.000000,0.000000;") != std::string::npos);
    assert(cleared.find("21=0.000000,0.000000,0.000000,0.000000;") != std::string::npos);
    assert(cleared.find("matrices;") == std::string::npos);
    assert(cleared.find("shadow:0;") != std::string::npos);
    assert(cleared.find("flag:0;") != std::string::npos);

    return 0;
}
