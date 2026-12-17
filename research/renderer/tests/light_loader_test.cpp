#include "../light_loader.cpp"

#include <cassert>
#include <deque>
#include <string>
#include <vector>

using namespace prototype_research;

struct ScriptedLoader : LightLoaderServices {
    std::deque<std::uint32_t> properties;
    std::deque<std::uint32_t> scalars;
    std::deque<Vec3> vectors;
    std::deque<std::uint32_t> sub_tags;
    std::vector<std::string> calls;
    int texture = 0;

    bool has_next_property() override { return !properties.empty(); }
    void advance_property() override { calls.push_back("advance"); }
    std::uint32_t read_property_tag() override {
        const std::uint32_t tag = properties.front();
        properties.pop_front();
        return tag;
    }
    void end_property() override { calls.push_back("end"); }
    bool has_next_sub_property() override { return !sub_tags.empty(); }
    void advance_sub_property() override { calls.push_back("sub_advance"); }
    std::uint32_t read_sub_tag() override {
        const std::uint32_t tag = sub_tags.front();
        sub_tags.pop_front();
        return tag;
    }
    void push_back_sub_tag(std::uint32_t tag) override { sub_tags.push_front(tag); }
    void end_sub_property() override { calls.push_back("sub_end"); }
    std::uint32_t read_u32() override {
        const std::uint32_t value = scalars.front();
        scalars.pop_front();
        return value;
    }
    Vec3 read_vec3() override {
        const Vec3 value = vectors.front();
        vectors.pop_front();
        return value;
    }
    void* load_texture() override { return &texture; }
    void set_colour(Vec4 v) override {
        calls.push_back("colour:" + std::to_string(v.x) + "," + std::to_string(v.w));
    }
    void set_values_194(Vec3 v) override { calls.push_back("194:" + std::to_string(v.x)); }
    void set_enable(bool v) override { calls.push_back("enable:" + std::to_string(v)); }
    void set_direction(Vec3 v) override { calls.push_back("direction:" + std::to_string(v.x)); }
    void set_position(Vec3 v) override { calls.push_back("position:" + std::to_string(v.x)); }
    void set_cone_120(float v) override { calls.push_back("cone120:" + std::to_string(v)); }
    void set_cone_124(float v) override { calls.push_back("cone124:" + std::to_string(v)); }
    void set_shadow(void* t, float v) override {
        calls.push_back(std::string("shadow:") + (t != nullptr ? "tex" : "none") +
                        ":" + std::to_string(v));
    }
    void set_shadow_enabled(bool v) override {
        calls.push_back("shadow_enabled:" + std::to_string(v));
    }
    void set_shadow_params(float a, float b, float c) override {
        calls.push_back("shadow_params:" + std::to_string(a) + "," + std::to_string(b) +
                        "," + std::to_string(c));
    }
    void configure_decay(bool on, float a, float b) override {
        calls.push_back("decay:" + std::to_string(on) + "," + std::to_string(a) +
                        "," + std::to_string(b));
    }
    void set_decay_texture(void* t, float v) override {
        calls.push_back("decay_texture:" + std::to_string(t != nullptr) + ":" +
                        std::to_string(v));
    }
    void set_unknown_09(bool v) override { calls.push_back("u09:" + std::to_string(v)); }
    void set_unknown_10(float v) override { calls.push_back("u10:" + std::to_string(v)); }
    void set_unknown_11(void* t, Vec3 a, Vec3 b) override {
        calls.push_back("u11:" + std::to_string(t != nullptr) + ":" +
                        std::to_string(a.x) + "," + std::to_string(b.x));
    }
    void set_unknown_f0(Vec3 v) override { calls.push_back("f0:" + std::to_string(v.z)); }

    std::string joined() const {
        std::string all;
        for (const std::string& call : calls) all += call + ";";
        return all;
    }
};

int main() {
    LoaderGlobals globals;
    globals.color_scale = 2.0f;
    globals.default_shadow = 3.0f;
    globals.unknown_mask = 0x4;

    ScriptedLoader services;
    // Prelude: packed colour, three +0x194 values, enable byte.
    services.scalars = {0x80402010u, 7, 8, 9, 1,
                        11, 12,             // cone angles
                        15,                // shadow sub-value
                        1, 21, 22, 23,     // flag + shadow params
                        1, 2, 3, 25,       // decay + decay sub-value
                        4, 26};            // u09 mask, u10
    services.properties = {0x13001, 0x13002, 0x13003, 0x13004, 0x13006,
                           0x13009, 0x13010, 0x13011, 0x13012};
    services.vectors = {{1, 0, 0}, {2, 0, 0}, {27, 28, 29}, {30, 31, 32}, {0, 0, 33}};
    services.sub_tags = {0x1300E, 0x1300F, 0x13013, 0x1300C, 0x1300D};

    load_light_properties(globals, services);
    const std::string joined = services.joined();
    assert(joined.find("colour:128.000000,256.000000;") != std::string::npos);
    assert(joined.find("194:7.000000;") != std::string::npos);
    assert(joined.find("enable:1;") != std::string::npos);
    assert(joined.find("direction:1.000000;") != std::string::npos);
    assert(joined.find("position:2.000000;") != std::string::npos);
    assert(joined.find("cone120:11.000000;") != std::string::npos);
    assert(joined.find("cone124:12.000000;") != std::string::npos);
    assert(joined.find("shadow:tex:15.000000;") != std::string::npos);
    assert(joined.find("shadow_enabled:1;") != std::string::npos);
    assert(joined.find("shadow_params:21.000000,22.000000,23.000000;") != std::string::npos);
    assert(joined.find("decay:1,2.000000,3.000000;") != std::string::npos);
    assert(joined.find("decay_texture:1:25.000000;") != std::string::npos);
    assert(joined.find("u09:1;") != std::string::npos);
    assert(joined.find("u10:26.000000;") != std::string::npos);
    assert(joined.find("u11:1:27.000000,30.000000;") != std::string::npos);
    assert(joined.find("f0:33.000000;") != std::string::npos);

    // Tags outside the 0x13001..0x13012 table take the switch default.
    ScriptedLoader unknown;
    unknown.scalars = {0, 0, 0, 0, 0};
    unknown.properties = {0x13005, 0x14000};
    load_light_properties(globals, unknown);
    assert((unknown.calls == std::vector<std::string>{
        "colour:0.000000,0.000000", "194:0.000000", "enable:0",
        "advance", "end", "advance", "end"}));
    assert(unknown.scalars.empty());

    return 0;
}
