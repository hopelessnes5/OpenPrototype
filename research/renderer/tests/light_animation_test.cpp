#include "../light_animation.cpp"

#include <cassert>
#include <set>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingAnimation : AnimationServices {
    std::vector<std::string> calls;
    std::set<std::pair<std::uint32_t, std::uint32_t>> labels;
    float time = 2.75f;
    Vec3 now{1, 2, 3};
    Vec3 next{1.1f, 2, 3};
    std::uint32_t packed = 0x80402010u; // alpha=0x80, r=0x40, g=0x20, b=0x10
    std::uint8_t enable = 1;

    float animation_time() override { calls.push_back("time"); return time; }
    void begin_frame() override { calls.push_back("begin"); }
    bool has_label(std::uint32_t a, std::uint32_t b) override {
        return labels.count({a, b}) != 0;
    }
    Vec3 current_vector() override { calls.push_back("current"); return now; }
    Vec3 vector_at(float t) override { calls.push_back("at:" + std::to_string(t)); return next; }
    std::uint32_t decode_color(float t, float*) override {
        calls.push_back("color:" + std::to_string(t));
        return packed;
    }
    void prepare_direction(float t) override { calls.push_back("prepare:" + std::to_string(t)); }
    Vec3 direction_vector(float) override { calls.push_back("direction"); return {4, 5, 6}; }
    std::uint8_t decode_enable(float, float*) override { calls.push_back("enable_decode"); return enable; }
    void set_colour(Vec4 c) override {
        calls.push_back("set_colour:" + std::to_string(c.x) + "," + std::to_string(c.y) + "," +
                        std::to_string(c.z) + "," + std::to_string(c.w));
    }
    void set_position(Vec3 v) override {
        calls.push_back("set_position:" + std::to_string(v.x));
    }
    void set_direction(Vec3 v) override {
        calls.push_back("set_direction:" + std::to_string(v.x));
    }
    void set_values_194(Vec3 v) override {
        calls.push_back("set_194:" + std::to_string(v.y));
    }
    void set_cone_angle_120(float v) override {
        calls.push_back("set_120:" + std::to_string(v));
    }
    void set_cone_angle_124(float v) override {
        calls.push_back("set_124:" + std::to_string(v));
    }
    void set_enable_byte(std::uint8_t v) override {
        calls.push_back("set_enable:" + std::to_string(static_cast<int>(v)));
    }
};

int main() {
    AnimationLabels labels;
    AnimationGlobals globals;
    globals.teleport_threshold = 0.5f;
    globals.color_scale = 2.0f;
    LightFieldState light{};
    AnimationController controller{&light};
    RecordingAnimation services;

    // No labels: only time and frame begin are observed.
    update_light_animation(controller, globals, labels, services);
    assert((services.calls == std::vector<std::string>{"time", "begin"}));

    // All six labels: colour is unpacked from the four byte fields, cone
    // angles take the first two direction floats, enable is decoded.
    services.calls.clear();
    services.labels = {
        {labels.parm, labels.vect}, {labels.clear, labels.clear},
        {labels.rigid, labels.vect}, {labels.atten, labels.vect},
        {labels.cone, labels.vect}, {labels.label, labels.boolean},
    };
    update_light_animation(controller, globals, labels, services);
    std::string all;
    for (const std::string& call : services.calls) all += call + ";";
    assert(all.find("set_colour:128.000000,64.000000,32.000000,256.000000;") != std::string::npos);
    assert(all.find("set_position:1.000000;") != std::string::npos);
    assert(all.find("set_direction:4.000000;") != std::string::npos);
    assert(all.find("set_194:5.000000;") != std::string::npos);
    assert(all.find("set_120:4.000000;") != std::string::npos);
    assert(all.find("set_124:5.000000;") != std::string::npos);
    assert(all.find("set_enable:1;") != std::string::npos);

    // A large jump between the current and next vector snaps the time used
    // by the colour and direction producers back to floor(time) = 2.
    services.calls.clear();
    services.next = {9, 2, 3};
    update_light_animation(controller, globals, labels, services);
    assert(services.calls[0] == "time" && services.calls[1] == "begin");
    assert(services.calls[3] == "at:3.750000");
    std::string snapped;
    for (const std::string& call : services.calls) snapped += call + ";";
    assert(snapped.find("color:2.000000;") != std::string::npos);
    assert(snapped.find("prepare:2.000000;") != std::string::npos);

    // A null light suppresses every property update after the frame begin.
    services.calls.clear();
    controller.light = nullptr;
    update_light_animation(controller, globals, labels, services);
    assert((services.calls == std::vector<std::string>{"time", "begin"}));

    return 0;
}
