#include "../light_blend_controller.cpp"

#include <cassert>
#include <deque>
#include <set>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingBlend : BlendServices {
    std::vector<std::string> calls;
    std::set<std::pair<std::uint32_t, std::uint32_t>> labels;
    std::deque<float> times;
    std::deque<float> weights;
    std::deque<std::uint32_t> colours;
    std::deque<Vec3> vectors;
    std::deque<std::uint8_t> enables;

    void begin_sample() override { calls.push_back("begin"); }
    float sample_time() override {
        const float value = times.front(); times.pop_front(); return value;
    }
    float blend_weight() override {
        const float value = weights.front(); weights.pop_front(); return value;
    }
    bool has_label(std::uint32_t a, std::uint32_t b) override { return labels.count({a, b}) != 0; }
    std::uint32_t decode_color(float) override {
        const std::uint32_t value = colours.front(); colours.pop_front(); return value;
    }
    Vec3 vector_at(float) override {
        const Vec3 value = vectors.front(); vectors.pop_front(); return value;
    }
    std::uint8_t decode_enable(float) override {
        const std::uint8_t value = enables.front(); enables.pop_front(); return value;
    }
    void set_position(Vec3 v) override { calls.push_back("position:" + std::to_string(v.x)); }
    void set_direction(Vec3 v) override { calls.push_back("direction:" + std::to_string(v.x)); }
    void set_values_194(Vec3 v) override { calls.push_back("194:" + std::to_string(v.y)); }
    void set_cone_120(float v) override { calls.push_back("cone120:" + std::to_string(v)); }
    void set_cone_124(float v) override { calls.push_back("cone124:" + std::to_string(v)); }
    void set_colour(Vec4 v) override {
        calls.push_back("colour:" + std::to_string(v.x) + "," + std::to_string(v.y) + "," +
                        std::to_string(v.z) + "," + std::to_string(v.w));
    }
    void set_enable(bool v) override {
        calls.push_back("enable:" + std::to_string(v));
    }
    std::string joined() const {
        std::string all;
        for (const std::string& call : calls) all += call + ";";
        return all;
    }
};

int main() {
    BlendLabels labels;
    BlendGlobals globals;
    globals.color_scale = 2.0f;
    globals.enable_threshold = 0.5f;

    int light = 0;
    BlendController controller{&light, 1};
    RecordingBlend services;
    services.labels = {
        {labels.clear, labels.clear}, {labels.parm, labels.vect},
        {labels.rigid, labels.vect}, {labels.atten, labels.vect},
        {labels.cone, labels.vect}, {labels.label, labels.boolean},
    };
    services.times = {2.0f};
    services.weights = {0.5f};
    services.colours = {0x80402010u}; // a=0x80, r=0x40, g=0x20, b=0x10
    services.vectors = {{2, 4, 6}, {4, 6, 8}, {6, 8, 10}, {8, 10, 12}};
    services.enables = {1};

    update_blended_light(controller, globals, labels, services);
    const std::string joined = services.joined();
    assert(joined.find("colour:64.000000,32.000000,16.000000,128.000000;") != std::string::npos);
    assert(joined.find("position:1.000000;") != std::string::npos);
    assert(joined.find("direction:2.000000;") != std::string::npos);
    assert(joined.find("194:4.000000;") != std::string::npos);
    assert(joined.find("cone120:4.000000;") != std::string::npos);
    assert(joined.find("cone124:5.000000;") != std::string::npos);
    // 1 * 0.5 == threshold 0.5, and the binary takes the JBE (false) branch.
    assert(joined.find("enable:0;") != std::string::npos);

    // Two samples blend with weight/complement; clamped bytes saturate.
    services.calls.clear();
    controller.sample_count = 2;
    services.times = {1.0f, 2.0f};
    services.weights = {0.5f, 0.5f};
    services.colours = {0xFF000000u, 0x00FFFFFFu};
    // Each sample reads four vectors: position, direction, +0x194, cone.
    services.vectors = {{1, 0, 0}, {3, 0, 0}, {1, 0, 0}, {3, 0, 0},
                        {3, 0, 0}, {1, 0, 0}, {3, 0, 0}, {1, 0, 0}};
    services.enables = {1, 0};
    update_blended_light(controller, globals, labels, services);
    const std::string blend = services.joined();
    assert(blend.find("colour:254.000000,254.000000,254.000000,126.000000;") != std::string::npos);
    assert(blend.find("position:1.750000;") != std::string::npos);

    // A null light suppresses all work.
    services.calls.clear();
    controller.light = nullptr;
    update_blended_light(controller, globals, labels, services);
    assert(services.calls.empty());

    return 0;
}
