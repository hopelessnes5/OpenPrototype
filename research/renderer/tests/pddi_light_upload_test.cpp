#include "../pddi_light_upload.cpp"

#include <cassert>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingUpload : PddiUploadServices {
    std::vector<std::string> calls;
    bool enabled = true;
    float intensity = 2.0f;
    float range = 0.25f;
    float second_colour = 0.75f;

    float intensity_scale(const Light&, int mode) override {
        calls.push_back("intensity:" + std::to_string(mode));
        return intensity;
    }
    float range_scale(const Light&) override { calls.push_back("range_scale"); return range; }
    float second_colour_factor(const Light&) override { return second_colour; }
    bool is_enabled(const Light&) override { return enabled; }
    void write_constant(ConstantGroup group, unsigned slot, const Vec4& v) override {
        const char* name = "?";
        switch (group) {
        case ConstantGroup::colour: name = "colour"; break;
        case ConstantGroup::direction: name = "direction"; break;
        case ConstantGroup::position: name = "position"; break;
        case ConstantGroup::range: name = "range"; break;
        }
        calls.push_back(std::string(name) + ":" + std::to_string(slot) + "=" +
                        std::to_string(v.x) + "," + std::to_string(v.y) + "," +
                        std::to_string(v.z) + "," + std::to_string(v.w));
    }
    void mark_dirty() override { calls.push_back("dirty"); }
    void setup_shadow(const Light&) override { calls.push_back("shadow_setup"); }
    void finish_shadow(unsigned slot) override {
        calls.push_back("shadow_finish:" + std::to_string(slot));
    }
    std::string joined() const {
        std::string all;
        for (const std::string& call : calls) all += call + ";";
        return all;
    }
};

int main() {
    DecayRange bounded{1, 0.0f, 2.0f};
    DecayRange unbounded{0, 0.0f, 10000.0f};
    Light light{LightType::spot, true, &bounded, {1, 2, 3}, nullptr,
                {0.5f, 0.25f, 0.125f, 4.0f}};
    PddiLight source;
    source.light = light;
    source.direction = {0, 0, 1};
    source.cone = ConeCoefficients{1.5f, 0.25f, 0.75f, 1.25f};

    PddiUploadGlobals globals;
    globals.default_range_a = 10.0f;
    globals.default_range_b = 20.0f;
    RecordingUpload services;

    upload_pddi_light(source, 2, 0, globals, services);
    const std::string joined = services.joined();
    // red/green/blue are multiplied by alpha 4 and scale 2.
    assert(joined.find("colour:2=4.000000,2.000000,1.000000,0.750000;") != std::string::npos);
    assert(joined.find("direction:2=-0.000000,-0.000000,-1.000000,0.250000;") != std::string::npos);
    assert(joined.find("position:2=1.000000,2.000000,3.000000,1.500000;") != std::string::npos);
    assert(joined.find("range:2=0.750000,1.250000,0.000000,0.250000;") != std::string::npos);
    assert(joined.find("shadow_setup;") != std::string::npos);
    assert(joined.find("shadow_finish:2;") != std::string::npos);

    // kind == 0 keeps the default range pair; a disabled light skips shadow.
    source.light.decay = &unbounded;
    services.calls.clear();
    services.enabled = false;
    upload_pddi_light(source, 0, 1, globals, services);
    const std::string second = services.joined();
    assert(second.find("range:0=10.000000,20.000000,0.000000,0.250000;") != std::string::npos);
    assert(second.find("shadow_setup;") == std::string::npos);
    assert(second.find("intensity:1;") != std::string::npos);

    return 0;
}
