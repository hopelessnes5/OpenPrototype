#include "../shader_light_constants.cpp"

#include <cassert>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingShader : ShaderUploadServices {
    std::vector<std::string> calls;
    float factor = 0.25f;
    Vec3 attenuation{2.0f, 0.0f, -4.0f};

    float colour_factor(const Light&) override { return factor; }
    Vec3 light_position(const Light& light) override { return light.position; }
    Vec3 light_direction(const Light&) override { return {0, 0, 1}; }
    Vec4 light_colour(const Light& light) override { return light.color; }
    Vec3 attenuation_values(const Light&) override { return attenuation; }
    void mark_dirty(std::uint32_t bit) override {
        calls.push_back("dirty:" + std::to_string(bit));
    }
    void write_constant(std::uint32_t index, const Vec4& v) override {
        calls.push_back(std::to_string(index) + "=" + std::to_string(v.x) + "," +
                        std::to_string(v.y) + "," + std::to_string(v.z) + "," +
                        std::to_string(v.w));
    }
    void finish_spot_path(const Light&) override { calls.push_back("spot_tail"); }
    std::string joined() const {
        std::string all;
        for (const std::string& call : calls) all += call + ";";
        return all;
    }
};

int main() {
    DecayRange decay{1, 0.0f, 2.0f};
    Light light{LightType::spot, true, &decay, {1, 2, 3}, nullptr,
                {4.0f, 8.0f, 12.0f, 2.0f}};
    ShaderSlotIndices indices{10, 11, 12, 13, 14, 15};
    ShaderUploadGlobals globals;
    RecordingShader services;

    upload_shader_light_constants(light, indices, globals, services);
    const std::string joined = services.joined();
    // factor 0.25: colour A = rgb * 0.25, colour B = rgb * 0.75, alpha = 1.
    assert(joined.find("10=1.000000,2.000000,3.000000,1.000000;") != std::string::npos);
    assert(joined.find("11=3.000000,6.000000,9.000000,1.000000;") != std::string::npos);
    assert(joined.find("spot_tail;") != std::string::npos);
    assert(joined.find("12=1.000000,2.000000,3.000000,0.000000;") != std::string::npos);
    assert(joined.find("14=0.500000,0.000000,-0.250000,0.000000;") != std::string::npos);
    assert(joined.find("15=0.000000,1.000000,0.000000,1.000000;") != std::string::npos);

    // A non-positive factor clears the first colour constant and copies the
    // raw colour into the second one.
    services.calls.clear();
    services.factor = 0.0f;
    upload_shader_light_constants(light, indices, globals, services);
    const std::string cleared = services.joined();
    assert(cleared.find("10=0.000000,0.000000,0.000000,1.000000;") != std::string::npos);
    assert(cleared.find("11=4.000000,8.000000,12.000000,2.000000;") != std::string::npos);

    // Type flags follow +0x18C: directional sets the first pair, point the
    // third component, spot the fourth.
    services.calls.clear();
    services.factor = 0.5f;
    Light point{LightType::point, true, &decay, {0, 0, 0}, nullptr, {1, 1, 1, 1}};
    upload_shader_light_constants(point, indices, globals, services);
    assert(services.joined().find("15=0.000000,1.000000,1.000000,0.000000;") != std::string::npos);
    services.calls.clear();
    Light directional{LightType::directional, true, &decay, {0, 0, 0}, nullptr, {1, 1, 1, 1}};
    upload_shader_light_constants(directional, indices, globals, services);
    assert(services.joined().find("15=1.000000,0.000000,0.000000,0.000000;") != std::string::npos);

    return 0;
}
