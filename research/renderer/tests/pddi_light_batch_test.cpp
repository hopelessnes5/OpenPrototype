#include "../pddi_light_batch.cpp"

#include <cassert>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingBatch : BatchServices {
    std::vector<std::string> calls;
    EyeSphere eye{0, 0, 0, 1};
    bool simple = false;

    EyeSphere eye_sphere() override { calls.push_back("eye"); return eye; }

    LightSphere light_sphere(const Light& light) override {
        return {light.position.x, light.position.y, light.position.z, 1.0f};
    }

    void upload_light(const Light& light, unsigned slot, int mode) override {
        assert(mode == 0);
        calls.push_back("upload:" + std::to_string(reinterpret_cast<std::uintptr_t>(&light)) +
                        "@" + std::to_string(slot));
    }

    void clear_three_constant_slots() override { calls.push_back("clear"); }
    bool simple_path() override { return simple; }
    void draw_simple(float scale) override {
        calls.push_back("draw_simple:" + std::to_string(scale));
    }
    void draw_with_matrices(float scale) override {
        calls.push_back("draw_full:" + std::to_string(scale));
    }
};

int main() {
    DecayRange decay{0, 0.0f, 10000.0f};
    Light spot_a{LightType::spot, true, &decay, {0, 0, 0}, nullptr};
    Light spot_b{LightType::spot, true, &decay, {1, 0, 0}, nullptr};
    Light spot_c{LightType::spot, true, &decay, {2, 0, 0}, nullptr};
    Light spot_d{LightType::spot, true, &decay, {0, 0, 1}, nullptr};
    Light point{LightType::point, true, &decay, {0, 0, 0}, nullptr};
    Light far_spot{LightType::spot, true, &decay, {20, 0, 0}, nullptr};

    RecordingBatch services;
    SubmissionGlobals globals;
    globals.scale = 2.0f;
    globals.flags_17c = 0x7;

    // Two spots: one group, three slot clears, two uploads at slots 0/1, one draw.
    submit_spot_light_batch({&spot_a, &point, &spot_b, &far_spot}, globals, services);
    assert(globals.flags_17c == 0x1); // bits 0x4 and 0x2 cleared
    assert(services.calls.size() == 5);
    assert(services.calls[0] == "eye");
    assert(services.calls[1] == "clear");
    assert(services.calls[2].find("@0") != std::string::npos);
    assert(services.calls[3].find("@1") != std::string::npos);
    assert(services.calls[4].find("draw_full:2") != std::string::npos);

    // Four spots: two groups; the trailing partial group still clears three
    // slots and restarts the slot index at zero. The simple vtable path is
    // selected by the flag.
    services.calls.clear();
    services.simple = true;
    submit_spot_light_batch({&spot_a, &spot_b, &spot_c, &spot_d}, globals, services);
    const std::string joined = [&] {
        std::string all;
        for (const std::string& call : services.calls) all += call + ";";
        return all;
    }();
    assert(joined.find("upload:" + std::to_string(reinterpret_cast<std::uintptr_t>(&spot_c)) + "@2;") != std::string::npos);
    assert(joined.find("upload:" + std::to_string(reinterpret_cast<std::uintptr_t>(&spot_d)) + "@0;") != std::string::npos);
    assert(joined.find("draw_simple:2") != std::string::npos);

    // An empty selection performs no clear and no draw.
    services.calls.clear();
    submit_spot_light_batch({&point, &far_spot}, globals, services);
    assert((services.calls == std::vector<std::string>{"eye"}));

    // The accepted array holds at most 64 entries even with more input.
    std::vector<Light> many(80);
    std::vector<const Light*> pointers;
    for (std::size_t i = 0; i < many.size(); ++i) {
        many[i] = Light{LightType::spot, true, &decay, {0, 0, 0}, nullptr};
        pointers.push_back(&many[i]);
    }
    services.calls.clear();
    submit_spot_light_batch(pointers, globals, services);
    unsigned uploads = 0;
    for (const std::string& call : services.calls) {
        if (call.rfind("upload:", 0) == 0) ++uploads;
    }
    assert(uploads == 64);

    return 0;
}
