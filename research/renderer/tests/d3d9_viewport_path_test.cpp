#include "../d3d9_viewport_path.cpp"

#include <cassert>
#include <cstdint>
#include <vector>

using namespace prototype_research::d3d9_viewport;

namespace {

struct PlaneFetch {
    unsigned id;
    Float4 value;
};

struct RecordingPlaneSource : IPlaneSource {
    std::vector<PlaneFetch> fetches;
    Float4 get(unsigned id) override {
        Float4 value;
        for (unsigned c = 0; c < 4; ++c) {
            value.values[c] = static_cast<float>(id + c);
        }
        fetches.push_back({id, value});
        return value;
    }
};

struct ConditionalCopyObservation {
    std::uintptr_t destination = 0;
    std::uintptr_t source = 0;
    unsigned calls = 0;
    bool planes_fetched_before_copy = false;
    RecordingPlaneSource* source8 = nullptr;
};

void record_conditional_copy(std::uintptr_t destination, std::uintptr_t source,
                             void* user_data) {
    auto& observation = *static_cast<ConditionalCopyObservation*>(user_data);
    observation.destination = destination;
    observation.source = source;
    ++observation.calls;
    // Test-only probe: no plane has been fetched yet at this point in 0x10754D50.
    observation.planes_fetched_before_copy =
        observation.source8 != nullptr && !observation.source8->fetches.empty();
}

struct DeviceCall {
    enum class Kind { SetTransform, SetViewport, GetViewport } kind;
    unsigned state = 0;
    Viewport9 viewport{};
};

struct RecordingDevice : ID3D9DeviceServices {
    std::vector<DeviceCall> calls;
    bool transform_result = true;
    bool viewport_result = true;
    Viewport9 viewport_to_return{17, 19, 640, 480, 0.0f, 1.0f};

    bool SetViewport(const Viewport9& vp) override {
        calls.push_back({DeviceCall::Kind::SetViewport, 0, vp});
        return viewport_result;
    }
    bool GetViewport(Viewport9& vp) override {
        calls.push_back({DeviceCall::Kind::GetViewport, 0, vp});
        vp = viewport_to_return;
        return viewport_result;
    }
    bool SetTransform(unsigned state, const Matrix4& matrix) override {
        (void)matrix;
        calls.push_back({DeviceCall::Kind::SetTransform, state, Viewport9{}});
        return transform_result;
    }
};

void test_owner_layout_and_accessor() {
    static_assert(offsetof(Holder, owner) == 0xD8, "0x10710B40 offset");
    Holder holder;
    ViewOwner owner;
    holder.owner = &owner;
    assert(view_owner_from_holder(holder) == &owner);
}

void test_main_view_order_and_fields() {
    Holder holder;
    ViewOwner owner;
    holder.owner = &owner;
    owner.prefix.camera_word_18 = 0xC1;
    owner.prefix.pointer_begin = 4;
    owner.prefix.pointer_end = 20; // (20 - 4) >> 2 == 4
    StateWords state;
    state.word_18 = 0x11;
    state.word_48 = 0x22;
    owner.prefix.state = &state;
    owner.prefix.primary.word_8 = 0xAA;
    owner.prefix.secondary.word_8 = 0xBB;

    RecordingPlaneSource source8;
    RecordingPlaneSource source4;
    ViewSource selected8{&source8, {1.0f, 2.0f, 3.0f}};
    ViewSource selected4{&source4, {4.0f, 5.0f, 6.0f}};
    ConditionalCopyObservation copy_observation;
    copy_observation.source8 = &source8;
    MainViewContext context{&holder, &selected8, &selected4, 0x1000,
                            record_conditional_copy, &copy_observation};
    ViewGlobals globals;

    std::uint32_t slot = render_main_view(context, globals, false);
    assert(slot == 0);
    assert(globals.last_view_id == 0 && globals.view_ready);
    assert(copy_observation.calls == 0);

    // [OBS] six 0x106DCC00 calls in the observed id order, then eye/record.
    assert(source8.fetches.size() == 6);
    assert(source4.fetches.empty());
    for (std::size_t i = 0; i < kViewPlaneIds.size(); ++i) {
        assert(source8.fetches[i].id == kViewPlaneIds[i]);
    }

    const ViewSlot& record = owner.slots[0];
    assert(record.index == 0);
    assert(record.state_word_18 == 0x11 && record.state_word_48 == 0x22);
    assert(record.primary_word_8 == 0xAA && record.secondary_word_8 == 0xBB);
    assert(record.camera_word_18 == 0xC1);
    assert(record.light_pointer_count == 4);
    assert(record.view_plane_count == 6);
    assert(record.eye.x == 1.0f && record.eye.y == 2.0f && record.eye.z == 3.0f);
    assert(record.planes[0].values[0] == static_cast<float>(kViewPlaneIds[0]));
    assert(record.planes[5].values[3] == static_cast<float>(kViewPlaneIds[5] + 3u));

    // [OBS] +8 is preferred; when it is null, +4 supplies planes and eye.
    context.source8 = nullptr;
    slot = render_main_view(context, globals, false);
    assert(slot == 1);
    assert(source4.fetches.size() == 6);
    assert(owner.slots[1].eye.x == 4.0f && owner.slots[1].eye.z == 6.0f);

    // [OBS] The conditional copy precedes the plane fetches.
    source4.fetches.clear();
    copy_observation.source8 = &source4; // probe the source selected for this call
    ViewRequest unused_request;
    (void)unused_request;
    render_main_view(context, globals, true);
    assert(copy_observation.calls == 1);
    assert(copy_observation.destination == 0x1088);
    assert(copy_observation.source == 0x1058);
    assert(!copy_observation.planes_fetched_before_copy);
    assert(source4.fetches.size() == 6);
    assert(globals.last_view_id == 2);
}

void test_slot_exhaustion_and_secondary_call_site() {
    Holder holder;
    ViewOwner owner;
    holder.owner = &owner;
    RecordingPlaneSource planes;
    ViewSource source{&planes, {}};
    MainViewContext context{&holder, &source, nullptr, 0, nullptr, nullptr};
    ViewGlobals globals;

    for (unsigned i = 0; i < kMaxViews; ++i) {
        assert(render_main_view(context, globals, false) == i);
    }
    assert(render_main_view(context, globals, false) == kNoView);
    assert(globals.view_ready); // [OBS] set even with no free slot

    // [OBS] 0x1040DB63 stores the 0x10728E30 return at caller+0x510.
    SecondaryCaller secondary;
    ViewRequest request;
    assert(secondary_create_view(secondary, owner, request) == kNoView);
    assert(secondary.view_slot == kNoView);
}

void test_viewport_boundaries() {
    ViewOwner owner;
    RecordingPlaneSource planes;
    ViewSource source{&planes, {}};
    Holder holder;
    holder.owner = &owner;
    MainViewContext context{&holder, &source, nullptr, 0, nullptr, nullptr};
    ViewGlobals globals;
    assert(render_main_view(context, globals, false) == 0);
    const ViewportIdentity identity = identity_from_record(owner.slots[0]);
    assert(identity.slot == 0 && identity.plane_count == 6);
    assert(identity.eye.x == 0.0f && identity.eye.y == 0.0f && identity.eye.z == 0.0f);

    Matrix4 projection{};
    projection.m[0] = 2.0f;

    // [POL] null device: no D3D9 calls at all.
    ViewportOutcome outcome = apply_projection_viewport(nullptr, identity,
                                                        ViewportSize{800, 600}, projection);
    assert(!outcome.applied && !outcome.transform_set && !outcome.viewport_set);
    Viewport9 ignored{};
    assert(!read_current_viewport(nullptr, ignored)); // null guard

    // [POL] zero width or height: no D3D9 calls.
    RecordingDevice device;
    outcome = apply_projection_viewport(&device, identity, ViewportSize{0, 600}, projection);
    assert(!outcome.applied && device.calls.empty());
    outcome = apply_projection_viewport(&device, identity, ViewportSize{800, 0}, projection);
    assert(!outcome.applied && device.calls.empty());

    // [POL] ordered SetTransform then SetViewport with the supplied width/height.
    outcome = apply_projection_viewport(&device, identity, ViewportSize{800, 600}, projection);
    assert(outcome.applied && outcome.transform_set && outcome.viewport_set);
    assert(device.calls.size() == 2);
    assert(device.calls[0].kind == DeviceCall::Kind::SetTransform);
    assert(device.calls[0].state == kD3dtsProjection);
    assert(device.calls[1].kind == DeviceCall::Kind::SetViewport);
    assert(device.calls[1].viewport.Width == 800 && device.calls[1].viewport.Height == 600);

    Viewport9 readback{};
    assert(read_current_viewport(&device, readback));
    assert(readback.Width == 640 && readback.Height == 480);
    assert(device.calls.back().kind == DeviceCall::Kind::GetViewport);

    // A failing SetViewport must not be reported as applied.
    device.viewport_result = false;
    outcome = apply_projection_viewport(&device, identity, ViewportSize{320, 240}, projection);
    assert(outcome.transform_set && !outcome.viewport_set && !outcome.applied);
}

void test_slot_indices_and_unproven_marker() {
    // [HYP] public D3D9 vtable slots; we expose them, we do not dispatch through them.
    assert(vtable_slot_set_transform() == 44);
    assert(vtable_slot_set_viewport() == 47);
    assert(vtable_slot_get_viewport() == 48);
    assert(kVtableSlotSetViewport == 0xBCu / 4u);
    assert(kVtableSlotGetViewport == 0xC0u / 4u);
    assert(kVtableSlotSetTransform == 0xB0u / 4u);

    // [UNPROVEN] This is the key honesty check: the D3D9 leg is not runtime proof.
    assert(!kD3D9CallPathProven);
}

} // namespace

int main() {
    test_owner_layout_and_accessor();
    test_main_view_order_and_fields();
    test_slot_exhaustion_and_secondary_call_site();
    test_viewport_boundaries();
    test_slot_indices_and_unproven_marker();
    return 0;
}
