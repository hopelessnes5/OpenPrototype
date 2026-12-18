#include "../camera_view.cpp"

#include <cassert>

using namespace prototype_research;

struct CallbackObservation {
    std::uintptr_t this_address = 0;
    std::uintptr_t argument_address = 0;
    unsigned calls = 0;
    ViewSource* source = nullptr;
    bool source_value_seen_at_callback = false;
};

static void test_conditional_camera_callback(std::uintptr_t this_address,
                                             std::uintptr_t argument_address,
                                             void* user_data) {
    auto& observation = *static_cast<CallbackObservation*>(user_data);
    observation.this_address = this_address;
    observation.argument_address = argument_address;
    ++observation.calls;
    observation.source_value_seen_at_callback =
        observation.source->planes.by_id[view_plane_ids[0]].values[0] == 99.0f;
    // Test-defined behavior: mutate the source record to make ordering visible.
    observation.source->planes.by_id[view_plane_ids[0]].values[0] = 77.0f;
}

int main() {
    Camera camera;
    camera.state.word_18 = 0x11;
    camera.state.word_48 = 0x22;
    camera.primary_view.word_8 = 0xAA;
    camera.secondary_view.word_8 = 0xBB;
    camera.word_18 = 0xCC;
    camera.pointer_begin = 4;
    camera.pointer_end = 12; // (12 - 4) / 4 == 2 pointer words
    ViewSource source4{};
    ViewSource source8{};
    source4.eye = {1.0f, 2.0f, 3.0f};
    source8.eye = {7.0f, 8.0f, 9.0f};
    for (unsigned i = 0; i < view_plane_count; ++i) {
        for (unsigned component = 0; component < 4; ++component) {
            source4.planes.by_id[view_plane_ids[i]].values[component] =
                static_cast<float>(100 + i * 10 + component);
            source8.planes.by_id[view_plane_ids[i]].values[component] =
                static_cast<float>(200 + i * 10 + component);
        }
    }
    // The view-record owner has its own unrelated data; the six float4s must
    // come from the selected +8/+4 source instead.
    camera.word_18 = 0xCC;
    CallbackObservation callback_observation;
    callback_observation.source = &source4;
    RenderContext context{&source4, &source8, &camera, 0x1000,
                          test_conditional_camera_callback, &callback_observation};
    assert(context.at_4 != nullptr && context.at_8 != nullptr);
    ViewGlobals globals;
    render_main_view(context, globals, false);

    assert(globals.view_ready);
    assert(globals.last_view_id == 0);
    assert(camera.in_use[0]);
    const ViewRecord& first = camera.records[0];
    assert(first.index == 0);
    assert(first.state_word_18 == 0x11 && first.state_word_48 == 0x22);
    assert(first.primary_word_8 == 0xAA && first.secondary_word_8 == 0xBB);
    assert(first.camera_word_18 == 0xCC && first.light_pointer_count == 2);
    assert(first.view_plane_count == view_plane_count);
    assert(first.view_planes[0].values[0] == 200.0f);
    assert(first.view_planes[0].values[3] == 203.0f);
    assert(first.view_planes[5].values[0] == 250.0f);
    assert(first.view_planes[5].values[3] == 253.0f);
    assert(first.eye.x == 7.0f && first.eye.y == 8.0f && first.eye.z == 9.0f);
    assert(callback_observation.calls == 0);

    // Context +8 is preferred; when it is null, +4 supplies the eye.
    source4.eye = {4.0f, 5.0f, 6.0f};
    context.at_8 = nullptr;
    assert(context.at_4 != nullptr); // valid fallback source remains available
    callback_observation.source = &source4;
    render_main_view(context, globals, false);
    assert(globals.last_view_id == 1);
    assert(camera.records[1].eye.x == 4.0f && camera.records[1].eye.z == 6.0f);
    assert(camera.records[1].view_planes[0].values[0] == 100.0f);

    // The bitset-copy callback occurs before fetching the selected source's
    // float4s. The callback's test-only mutation makes that ordering visible;
    // it does not claim that copying bitsets changes camera data.
    source4.planes.by_id[view_plane_ids[0]].values[0] = 99.0f;
    render_main_view(context, globals, true);
    assert(globals.last_view_id == 2);
    assert(callback_observation.calls == 1);
    assert(callback_observation.this_address == 0x1088);
    assert(callback_observation.argument_address == 0x1058);
    assert(callback_observation.source_value_seen_at_callback);
    assert(camera.records[2].view_planes[0].values[0] == 77.0f);
    assert(camera.records[2].view_planes[1].values[0] == 110.0f);

    // Eight slots only. A full camera returns 0xFFFFFFFF but still sets the
    // ready flag in 0x10754D50.
    for (unsigned i = 0; i < 10; ++i) render_main_view(context, globals, false);
    assert(globals.last_view_id == no_view);
    assert(globals.view_ready);
    for (bool used : camera.in_use) assert(used);

    return 0;
}
