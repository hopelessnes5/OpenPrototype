#include "../light_frame_driver.cpp"

#include <cassert>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingServices : LightFrameServices {
    std::vector<std::string> calls;
    int selection = 1;
    bool prepare = false;

    void* get_light_selection() override {
        calls.push_back("get_selection");
        return &selection;
    }
    void fill_light_selection(void* chosen, const void*) override {
        assert(chosen == &selection);
        calls.push_back("fill");
    }
    bool should_prepare(const void*) override {
        calls.push_back("flag_test");
        return prepare;
    }
    void prepare_lights(const void*, const void* chosen) override {
        assert(chosen == expected_view);
        calls.push_back("prepare");
    }
    void update_light_node(void* node, const void*) override {
        calls.push_back("update:" + std::to_string(reinterpret_cast<std::uintptr_t>(node)));
    }

    const void* expected_view = nullptr;
};

int main() {
    int pass_context = 0;
    int view_8 = 0;
    int view_4 = 0;

    LightFrameContext context;
    context.at_4 = &view_4;
    context.at_8 = &view_8;
    context.at_c = &pass_context;
    context.flags_20 = 1;

    RendererNode second, first;
    context.node_head = &first;
    first.next = &second;

    RecordingServices services;
    services.prepare = false;
    services.expected_view = &view_8;
    assert(run_light_frame(context, &pass_context, services) == &services.selection);
    assert((services.calls == std::vector<std::string>{
        "get_selection", "fill", "flag_test",
        "update:" + std::to_string(reinterpret_cast<std::uintptr_t>(&first)),
        "update:" + std::to_string(reinterpret_cast<std::uintptr_t>(&second)),
    }));

    // With the flag set the preparation call is inserted before the walk,
    // and +8 wins over +4.
    services.calls.clear();
    services.prepare = flag_test_with_zero(context);
    assert(services.prepare);
    run_light_frame(context, &pass_context, services);
    assert((services.calls == std::vector<std::string>{
        "get_selection", "fill", "flag_test", "prepare",
        "update:" + std::to_string(reinterpret_cast<std::uintptr_t>(&first)),
        "update:" + std::to_string(reinterpret_cast<std::uintptr_t>(&second)),
    }));

    // A null +8 falls back to +4; a clear flag skips preparation entirely.
    services.calls.clear();
    context.at_8 = nullptr;
    context.flags_20 = 0;
    services.prepare = flag_test_with_zero(context);
    services.expected_view = &view_4;
    context.node_head = nullptr;
    run_light_frame(context, &pass_context, services);
    assert((services.calls == std::vector<std::string>{
        "get_selection", "fill", "flag_test",
    }));

    return 0;
}
