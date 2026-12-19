// Readable behavioural reconstruction of the renderer-camera path of
// prototypeenginef.dll D331:
//   0x10754D50  render_main_view (the caller of 0x10728E30)
//   0x10728E30  create/update a render view, returning its slot index
//   0x10710B40  returns the view-record owner stored at holder +0xD8
// Image base 0x10000000. Research model only: not the original source, not an
// ABI overlay and not code for injection into the game.
//
// Evidence extracted from our own Ghidra project on 12 December 2026:
//   research/renderer/evidence/camera_view.txt     (decompiled functions)
//   research/renderer/evidence/camera_view_asm.txt (instruction check)
//   research/renderer/evidence/camera_helpers_asm.txt (helper bodies)
//   research/renderer/evidence/camera_plane_math_asm.txt (plane transform)
// The instructions confirm MOVSS reads from +0xC0/+0xC4/+0xC8 in 0x10754D50
// and the 0x10-byte float4 copy stride in 0x10728E30. The helper bodies show
// that 0x106DCC00 builds a world-space plane for a side ID. This model limits
// the helper call shape to the six values passed by 0x10754D50; it omits other
// observed side effects in 0x10728E30, including calls to 0x1063D290,
// 0x1063D280, 0x1063A6F0, 0x1063D390, and 0x10B7FA80. The exact semantic
// labels of the six returned side records and record metadata remain
// hypotheses beyond their observed offsets.
#include "light_selection.cpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace prototype_research {

constexpr unsigned max_views = 8;
constexpr unsigned no_view = 0xFFFFFFFFu;
constexpr unsigned view_plane_count = 6;

// The six side IDs passed to 0x106DCC00 by 0x10754D50.
constexpr std::array<unsigned, view_plane_count> view_plane_ids{0x10u, 0x20u, 8u, 4u, 1u, 2u};

// Each output occupies 0x10 bytes. The binary copies these four-float records
// with a 0x10-byte stride. Calling them planes remains an external hypothesis.
struct Float4 {
    std::array<float, 4> values{};
};

// The selected context object is passed as `this` to 0x106DCC00, which uses
// GetPlane and the matrix at +0x90 to write a world plane (four floats) for
// each side ID. Array indexing by ID is a convenient model, not an ABI layout
// claim.
struct WorldPlaneStore {
    std::array<Float4, 0x21> by_id{};

    Float4 get(unsigned id) const { return by_id[id]; }
};

// Selected from context+8, or context+4 when +8 is null. The eye is read at
// +0xC0/+0xC4/+0xC8; 0x106DCC00 is also called with this object as `this`.
struct ViewSource {
    WorldPlaneStore planes;
    Vec3 eye{0.0f, 0.0f, 0.0f};
};

using ConditionalCopyCallback = void (*)(std::uintptr_t destination_address,
                                         std::uintptr_t source_address,
                                         void* user_data);

// The two view descriptors read from camera +0x48 +0xB0 and +0xC0.
struct RendererViewDescriptor {
    std::uint32_t word_8 = 0;
};

// The object at camera +0x48; 0x10728E30 copies its words +0x18 and +0x48.
struct CameraState {
    std::uint32_t word_18 = 0;
    std::uint32_t word_48 = 0;
};

// The record at camera + slot*0xE0. Declaration order is semantic; only the
// comments carry offsets, and the record is not an ABI declaration. Only the
// fields that the reconstructed code writes are represented here.
struct ViewRecord {
    unsigned index = 0;                                  // +0x4A0
    std::uint32_t state_word_18 = 0;                     // +0x4A4
    std::uint32_t state_word_48 = 0;                     // +0x4A8
    std::uint32_t primary_word_8 = 0;                    // +0x4AC
    std::uint32_t secondary_word_8 = 0;                  // +0x550
    std::uint32_t camera_word_18 = 0;                    // +0x4B0
    std::uint32_t light_pointer_count = 0;               // +0x4B4
    std::array<Float4, view_plane_count> view_planes{};    // +0x4C0, stride 0x10
    unsigned view_plane_count = 0;                       // +0x548
    std::uint32_t param_8 = 0;                           // +0x54C
    Vec3 eye{0.0f, 0.0f, 0.0f};                          // +0x554, +0x558, +0x55C
    std::uint32_t param_7 = 0;                           // +0x560
};

struct Camera {
    CameraState state;
    RendererViewDescriptor primary_view;
    RendererViewDescriptor secondary_view;
    std::uint32_t word_18 = 0;
    std::uint32_t pointer_begin = 0;  // +0x30
    std::uint32_t pointer_end = 0;    // +0x34
    std::array<bool, max_views> in_use{};
    std::array<ViewRecord, max_views> records{};
};

// The globals written by 0x10754D50 after the call: DAT_111B8EC4 and
// DAT_11282ABC. The latter is set even when no slot was available.
struct ViewGlobals {
    unsigned last_view_id = no_view;
    bool view_ready = false;
};

struct ViewRequest {
    const CameraState* state = nullptr;
    const RendererViewDescriptor* primary = nullptr;
    const RendererViewDescriptor* secondary = nullptr;
    std::uint32_t camera_word_18 = 0;
    std::uint32_t light_pointer_count = 0;
    std::array<Float4, view_plane_count> view_planes{};
    Vec3 eye{0.0f, 0.0f, 0.0f};
    std::uint32_t param_7 = 0;
    std::uint32_t param_8 = 0;
};

// Partial model of the observed 0x10754D50 call to 0x10728E30, whose count is
// six. The original helper accepts a count; this model intentionally exposes
// only the six-value call shape verified for this caller. It models slot
// selection and selected record fields, not the helper's other observed side
// effects. Eight slots are reserved at camera +0x1F4; a full camera returns
// 0xFFFFFFFF. The binary never frees a slot in this function, so this model
// does not either.
unsigned create_or_update_view(Camera& camera, const ViewRequest& request) {
    unsigned slot = max_views;
    for (unsigned candidate = 0; candidate < max_views; ++candidate) {
        if (!camera.in_use[candidate]) {
            camera.in_use[candidate] = true;
            slot = candidate;
            break;
        }
    }
    if (slot == max_views) return no_view;

    ViewRecord& record = camera.records[slot];
    record.index = slot;
    if (request.state != nullptr) {
        record.state_word_18 = request.state->word_18;
        record.state_word_48 = request.state->word_48;
    }
    if (request.primary != nullptr) record.primary_word_8 = request.primary->word_8;
    if (request.secondary != nullptr) record.secondary_word_8 = request.secondary->word_8;
    record.camera_word_18 = request.camera_word_18;
    record.light_pointer_count = request.light_pointer_count;
    for (unsigned i = 0; i < view_plane_count; ++i) {
        record.view_planes[i] = request.view_planes[i];
    }
    record.view_plane_count = view_plane_count;
    record.param_8 = request.param_8;
    record.eye = request.eye;
    record.param_7 = request.param_7;
    return slot;
}

struct RenderContext {
    const ViewSource* at_4 = nullptr;
    const ViewSource* at_8 = nullptr;
    Camera* camera = nullptr; // holder +0xD8, supplied by 0x10710B40
    std::uintptr_t holder_address = 0;
    ConditionalCopyCallback conditional_copy_callback = nullptr;
    void* conditional_copy_user_data = nullptr;
};

// Reconstruction of 0x10754D50. The six float4 records and eye are fetched
// from the selected view source, while view records belong to the holder's
// separate owner object, and the resulting
// request is sent to 0x10728E30. The evidence does not establish behavior for
// a null owner or selected source; this model's owner-null early return and
// source non-null assertion are conveniences, not reconstructed null cases.
// `force` models the boolean parameter that
// makes the original call 0x1060F670, whose body copies a byte count derived
// as *(uint32_t*)this >> 3. A bitset interpretation is an inference, not a
// type established directly by these instructions.
void render_main_view(RenderContext& context, ViewGlobals& globals, bool force = false) {
    Camera* camera = context.camera;
    if (camera == nullptr) return;
    if (force && context.conditional_copy_callback != nullptr) {
        // 0x10754D50 sets ECX = holder+0x88 and passes holder+0x58.
        // The destination/source address expressions are observed. The
        // The pointed-to objects' layouts and contents are outside this model.
        context.conditional_copy_callback(context.holder_address + 0x88,
                                          context.holder_address + 0x58,
                                          context.conditional_copy_user_data);
    }

    const ViewSource* source = context.at_8 != nullptr ? context.at_8 : context.at_4;
    // The binary dereferences this source for all six 0x106DCC00 calls and
    // for the eye reads. Non-null is a caller precondition; null behavior is
    // intentionally unspecified in this reconstruction.
    assert(source != nullptr);

    ViewRequest request;
    request.state = &camera->state;
    request.primary = &camera->primary_view;
    request.secondary = &camera->secondary_view;
    request.camera_word_18 = camera->word_18;
    request.light_pointer_count = (camera->pointer_end - camera->pointer_begin) / 4u;
    for (unsigned i = 0; i < view_plane_count; ++i) {
        request.view_planes[i] = source->planes.get(view_plane_ids[i]);
    }
    request.eye = source->eye;

    globals.last_view_id = create_or_update_view(*camera, request);
    globals.view_ready = true;
}

} // namespace prototype_research
