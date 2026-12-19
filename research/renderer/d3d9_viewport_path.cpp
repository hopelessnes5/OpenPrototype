// Scoped behavioural model: the D3D9 viewport/projection boundary of the
// camera/view path in prototypeenginef.dll D331 (image base 0x10000000).
//
// Research reconstruction only: not the original source, not an ABI overlay,
// and not code for injection into the game.
//
// ---------------------------------------------------------------------------
// Evidence classes (kept distinct on purpose)
// ---------------------------------------------------------------------------
// [OBS]  Observation: an instruction / decompiled statement from OUR project.
// [INF]  Inference: a reading of observed offsets or order whose semantic name
//        is not established by the instruction itself.
// [HYP]  External hypothesis: public D3D9 documentation, not proved here.
// [POL]  Model policy: a guard or default chosen here, not an observed branch.
// [UNPROVEN] Boundary we could not establish within the export budget.
//
// Our evidence paths:
//   research/renderer/evidence/camera_view.txt          (0x10754D50, 0x10728E30,
//       0x10710B40 decompiled)
//   research/renderer/evidence/camera_view_asm.txt      (instruction check)
//   research/renderer/evidence/camera_helpers_asm.txt   (helper bodies)
//   research/renderer/evidence/d3d9_viewport_scan.txt   (read-only scan:
//       2,400,287 instructions; 225 CALLs with bracketed low displacement;
//       0 CALLs at 0xB0/0xB4/0xB8/0xBC/0xC0/0xC4)
//   research/renderer/evidence/d3d9_viewport_context.txt (context extraction:
//       the 0x107682DC [EAX+0xBC] read is an object list read, not a vtable
//       call; no decoded Direct3DCreate9 call site)
//   research/renderer/evidence/d3d9_viewport_summary.txt (explicit accounting)
//
// [OBS] 0x10710B40 returns *(void**)(holder + 0xD8) -- the camera/view owner.
// [OBS] 0x10754D50 calls 0x10710B40; with a non-zero boolean it calls 0x1060F670
//       (ECX = holder+0x88, argument holder+0x58); it fetches six float4 records
//       through 0x106DCC00 with ids {0x10,0x20,8,4,1,2}; it reads the eye from
//       source+0xC0/+0xC4/+0xC8; it calls 0x10728E30 with the owner's +0xB0/+0xC0
//       descriptors, count 6, the eye and two globals; the returned slot goes
//       to DAT_111B8EC4 and DAT_11282ABC is set to 1.
// [OBS] 0x10728E30 reserves one of 8 slots (in-use flags at +0x1F4), writes the
//       record at owner + slot*0xE0 starting at +0x4A0, and returns the slot or
//       0xFFFFFFFF when all eight are used. Its light-pointer count is computed
//       from owner +0x34 minus owner +0x30, shifted right by 2.
// [OBS] A second call site, 0x1040DB63, calls 0x10728E30 and stores its result
//       at caller+0x510 (d3d9_viewport_context.txt, lines 3617-3630).
// [UNPROVEN] No call through an IDirect3DDevice9 vtable slot for SetViewport,
//       GetViewport or SetTransform was found in the saved project, and no
//       decoded call to the d3d9.dll import Direct3DCreate9 (ordinal 9) was
//       found. This DLL's auto-analysis is known incomplete, so absence here is
//       not proof the engine never issued such calls. The proven model stops at
//       the view-record/global boundary; the D3D9 leg is exposed only as an
//       injectable, explicitly unproven service boundary.
//
// Both Ghidra exports were read-only, with -noanalysis and -readOnly.
#include <array>
#include <cstddef>
#include <cstdint>

namespace prototype_research {
namespace d3d9_viewport {

// ---------------------------------------------------------------------------
// [HYP] Public D3D9 ABI, zero-based vtable slots from d3d9helper.h
// ---------------------------------------------------------------------------
// SetTransform=44 (0xB0), GetTransform=45 (0xB4), MultiplyTransform=46 (0xB8),
// SetViewport=47 (0xBC), GetViewport=48 (0xC0), SetMaterial=49 (0xC4).
// D3DTRANSFORMSTATETYPE: D3DTS_VIEW=2, D3DTS_PROJECTION=3 [HYP].
// D3DVIEWPORT9 = {X,Y,Width,Height,MinZ,MaxZ} [HYP].
constexpr unsigned kVtableSlotSetTransform = 44; // 0xB0
constexpr unsigned kVtableSlotGetTransform = 45; // 0xB4
constexpr unsigned kVtableSlotSetViewport = 47;  // 0xBC
constexpr unsigned kVtableSlotGetViewport = 48;  // 0xC0
constexpr unsigned kD3dtsView = 2;
constexpr unsigned kD3dtsProjection = 3;

// False on purpose; tests assert this marker so nobody mistakes the D3D9 leg
// for runtime proof.
constexpr bool kD3D9CallPathProven = false;

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Matrix4 {
    std::array<float, 16> m{};
};

struct Viewport9 {
    std::uint32_t X = 0;
    std::uint32_t Y = 0;
    std::uint32_t Width = 0;
    std::uint32_t Height = 0;
    float MinZ = 0.0f;
    float MaxZ = 1.0f;
};

// [UNPROVEN] Injectable D3D9 boundary. Implementing this interface is a model
// convenience, not a claim that the engine called these methods. It does not
// emulate vtable dispatch; the slots are exposed as constants only.
struct ID3D9DeviceServices {
    virtual ~ID3D9DeviceServices() = default;
    virtual bool SetViewport(const Viewport9& vp) = 0;
    virtual bool GetViewport(Viewport9& vp) = 0;
    virtual bool SetTransform(unsigned state, const Matrix4& matrix) = 0;
};

// ---------------------------------------------------------------------------
// [OBS] Layout mirrors of the owner and record written by 0x10728E30
// ---------------------------------------------------------------------------
constexpr unsigned kMaxViews = 8;
constexpr std::uint32_t kNoView = 0xFFFFFFFFu;
constexpr std::size_t kInUseOffset = 0x1F4;
constexpr std::size_t kRecordBaseOffset = 0x4A0;
constexpr std::size_t kRecordStride = 0xE0;
constexpr std::array<unsigned, 6> kViewPlaneIds{0x10u, 0x20u, 8u, 4u, 1u, 2u};

struct Float4 {
    std::array<float, 4> values{};
};

// Bytes at owner + slot*0xE0 + 0x4A0. Comments carry the observed offsets;
// declaration order is the model's readable order, not an ABI declaration.
// Padding makes the 0xE0 stride and +0x4A0 base assertable.
struct ViewSlot {
    std::uint32_t index = 0;                // +0x4A0
    std::uint32_t state_word_18 = 0;        // +0x4A4
    std::uint32_t state_word_48 = 0;        // +0x4A8
    std::uint32_t primary_word_8 = 0;       // +0x4AC
    std::uint32_t camera_word_18 = 0;       // +0x4B0
    std::uint32_t light_pointer_count = 0;  // +0x4B4
    std::array<Float4, 6> planes{};         // +0x4B8, stride 0x10 (see note below)
    std::array<std::uint8_t, 0x30> gap_520{}; // unobserved span before +0x548
    std::uint32_t view_plane_count = 0;     // +0x548
    std::uint32_t param_8 = 0;              // +0x54C
    std::uint32_t secondary_word_8 = 0;     // +0x550
    Vec3 eye{};                             // +0x554, +0x558, +0x55C
    std::uint32_t param_7 = 0;              // +0x560
    std::uint32_t field_564 = 0;            // +0x564
    std::uint32_t field_568 = 0;            // +0x568
    std::uint32_t field_56c = 0;            // +0x56C
    std::uint32_t field_570 = 0;            // +0x570
    std::uint32_t field_574 = 0;            // +0x574
    std::array<std::uint8_t, 8> tail{};     // pad to 0xE0
};
// [OBS] The copy loop in 0x10728E30 expands four float4 copies per group,
// advances the destination by 0x40, then copies any remaining float4 values
// with a 0x10 stride. The first destination is owner+0x4B8; records do not
// overlap.
static_assert(sizeof(ViewSlot) == kRecordStride, "record stride must mirror 0x10728E30");
static_assert(offsetof(ViewSlot, planes) == 0x18, "planes start at owner+0x4B8");
static_assert(offsetof(ViewSlot, view_plane_count) == 0xA8, "count at owner+0x548");
static_assert(offsetof(ViewSlot, secondary_word_8) == 0xB0, "owner+0x550");
static_assert(offsetof(ViewSlot, eye) == 0xB4, "eye at owner+0x554");

struct StateWords {
    std::array<std::uint8_t, 0x18> before{};
    std::uint32_t word_18 = 0; // owner.state +0x18
    std::array<std::uint8_t, 0x48 - 0x18 - 4> middle{};
    std::uint32_t word_48 = 0; // owner.state +0x48
};

struct ViewDescriptor {
    std::array<std::uint8_t, 8> before{};
    std::uint32_t word_8 = 0; // descriptor +8
    std::array<std::uint8_t, 4> after{}; // pad to observed 0x10 stride
};
static_assert(sizeof(ViewDescriptor) == 0x10, "descriptor stride must be 0x10");

struct ViewOwnerPrefix {
    std::array<std::uint8_t, 0x18> before_camera_word{};
    std::uint32_t camera_word_18 = 0;  // +0x18
    std::array<std::uint8_t, 0x30 - 0x18 - 4> gap_1c{};
    std::uint32_t pointer_begin = 0;   // +0x30
    std::uint32_t pointer_end = 0;     // +0x34
    std::array<std::uint8_t, 0x48 - 0x38> gap_38{};
    StateWords* state = nullptr;       // +0x48
    std::array<std::uint8_t, 0xB0 - 0x50> gap_50{};
    ViewDescriptor primary{};          // +0xB0
    ViewDescriptor secondary{};        // +0xC0
    std::array<std::uint8_t, kInUseOffset - 0xD0> gap_d0{};
    std::array<std::uint8_t, kMaxViews> in_use{}; // +0x1F4
    std::array<std::uint8_t, kRecordBaseOffset - kInUseOffset - kMaxViews> gap_1fc{};
};
static_assert(offsetof(ViewOwnerPrefix, camera_word_18) == 0x18, "owner +0x18");
static_assert(offsetof(ViewOwnerPrefix, pointer_begin) == 0x30, "owner +0x30");
static_assert(offsetof(ViewOwnerPrefix, pointer_end) == 0x34, "owner +0x34");
static_assert(offsetof(ViewOwnerPrefix, state) == 0x48, "owner +0x48");
static_assert(offsetof(ViewOwnerPrefix, primary) == 0xB0, "owner +0xB0");
static_assert(offsetof(ViewOwnerPrefix, secondary) == 0xC0, "owner +0xC0");
static_assert(offsetof(ViewOwnerPrefix, in_use) == kInUseOffset, "owner +0x1F4");

struct ViewOwner {
    ViewOwnerPrefix prefix{};
    std::array<ViewSlot, kMaxViews> slots{};
};
static_assert(offsetof(ViewOwner, slots) == kRecordBaseOffset, "record base +0x4A0");

// [OBS] Holder used by the 0x10710B40 accessor.
struct Holder {
    std::array<std::uint8_t, 0xD8> before_owner{};
    ViewOwner* owner = nullptr; // +0xD8
};
static_assert(offsetof(Holder, owner) == 0xD8, "0x10710B40 reads holder+0xD8");

// [OBS] Globals written by 0x10754D50.
struct ViewGlobals {
    std::uint32_t last_view_id = kNoView; // DAT_111B8EC4
    bool view_ready = false;             // DAT_11282ABC
};

// ---------------------------------------------------------------------------
// [OBS] Confirmed call path
// ---------------------------------------------------------------------------
ViewOwner* view_owner_from_holder(Holder& holder) {
    return holder.owner; // 0x10710B40
}

// [INF] Injectable source for the six 0x106DCC00 float4 records. The ids are
// observed; the semantic meaning of each record remains a hypothesis.
struct IPlaneSource {
    virtual ~IPlaneSource() = default;
    virtual Float4 get(unsigned id) = 0;
};

// The eye and planes share the selected source in 0x10754D50 (+8, else +4).
struct ViewSource {
    IPlaneSource* planes = nullptr; // [INF] injectable 0x106DCC00 results
    Vec3 eye{};                     // [OBS] source +0xC0/+0xC4/+0xC8
};

struct ViewRequest {
    std::array<Float4, 6> planes{};
    Vec3 eye{};
    std::uint32_t param_7 = 0; // [INF] call-site globals DAT_11282AA8/AAC
    std::uint32_t param_8 = 0; // [INF] represented as caller-supplied values
};

std::uint32_t create_or_update_view(ViewOwner& owner, const ViewRequest& request) {
    std::uint32_t slot = kMaxViews;
    for (std::uint32_t candidate = 0; candidate < kMaxViews; ++candidate) {
        if (owner.prefix.in_use[candidate] == 0) {
            owner.prefix.in_use[candidate] = 1;
            slot = candidate;
            break;
        }
    }
    if (slot == kMaxViews) return kNoView; // [OBS] 0xFFFFFFFF; no slot is freed

    ViewSlot& record = owner.slots[slot];
    record.index = slot;                             // +0x4A0
    record.state_word_18 = owner.prefix.state ? owner.prefix.state->word_18 : 0; // +0x4A4
    record.state_word_48 = owner.prefix.state ? owner.prefix.state->word_48 : 0; // +0x4A8
    record.primary_word_8 = owner.prefix.primary.word_8;   // +0x4AC
    record.secondary_word_8 = owner.prefix.secondary.word_8; // +0x550
    record.camera_word_18 = owner.prefix.camera_word_18;   // +0x4B0
    record.light_pointer_count =
        (owner.prefix.pointer_end - owner.prefix.pointer_begin) >> 2; // +0x4B4
    for (std::size_t i = 0; i < kViewPlaneIds.size(); ++i) {
        record.planes[i] = request.planes[i];        // +0x4B8, stride 0x10
    }
    record.view_plane_count = static_cast<std::uint32_t>(kViewPlaneIds.size()); // +0x548
    record.param_8 = request.param_8;                // +0x54C
    record.eye = request.eye;                        // +0x554/+0x558/+0x55C
    record.param_7 = request.param_7;                // +0x560
    return slot;
}

using ConditionalCopy = void (*)(std::uintptr_t destination,
                                 std::uintptr_t source,
                                 void* user_data);

struct MainViewContext {
    Holder* holder = nullptr;
    ViewSource* source8 = nullptr; // [OBS] preferred when non-null
    ViewSource* source4 = nullptr; // [OBS] fallback when +8 is null
    std::uintptr_t holder_address = 0;
    ConditionalCopy conditional_copy = nullptr; // [OBS] 0x1060F670 path
    void* conditional_copy_user_data = nullptr;
};

// [OBS] Ordering of 0x10754D50: owner accessor, optional conditional copy,
// six plane fetches, eye read, 0x10728E30, globals.
std::uint32_t render_main_view(MainViewContext& context, ViewGlobals& globals,
                               bool force = false) {
    if (context.holder == nullptr) return kNoView; // [POL] null holder guard
    ViewOwner* owner = view_owner_from_holder(*context.holder); // 0x10754D5D
    if (owner == nullptr) return kNoView; // [POL] binary assumes non-null owner

    if (force && context.conditional_copy != nullptr) {
        // [OBS] ECX = holder+0x88, argument = holder+0x58.
        context.conditional_copy(context.holder_address + 0x88,
                                 context.holder_address + 0x58,
                                 context.conditional_copy_user_data);
    }

    ViewSource* source = context.source8 != nullptr ? context.source8 : context.source4;
    if (source == nullptr || source->planes == nullptr) return kNoView; // [POL]

    ViewRequest request;
    for (std::size_t i = 0; i < kViewPlaneIds.size(); ++i) {
        request.planes[i] = source->planes->get(kViewPlaneIds[i]);
    }
    request.eye = source->eye;

    globals.last_view_id = create_or_update_view(*owner, request);
    globals.view_ready = true; // [OBS] set even when no slot was available
    return globals.last_view_id;
}

// [OBS] Second 0x10728E30 call site stores its return in caller+0x510.
struct SecondaryCaller {
    std::array<std::uint8_t, 0x510> before{};
    std::uint32_t view_slot = 0; // +0x510
};
static_assert(offsetof(SecondaryCaller, view_slot) == 0x510, "second caller +0x510");

std::uint32_t secondary_create_view(SecondaryCaller& caller, ViewOwner& owner,
                                    const ViewRequest& request) {
    // [INF] The same helper is used; only the result store is directly observed.
    caller.view_slot = create_or_update_view(owner, request);
    return caller.view_slot;
}

// ---------------------------------------------------------------------------
// [UNPROVEN] D3D9 boundary: supplied for injection, not claimed as engine code
// ---------------------------------------------------------------------------
struct ViewportIdentity {
    std::uint32_t slot = kNoView; // [OBS] returned by 0x10728E30
    Vec3 eye{};                   // [OBS] record +0x554/+0x558/+0x55C
    std::uint32_t plane_count = 0;// [OBS] record +0x548
};

ViewportIdentity identity_from_record(const ViewSlot& record) {
    ViewportIdentity identity;
    identity.slot = record.index;
    identity.eye = record.eye;
    identity.plane_count = record.view_plane_count;
    return identity;
}

// [UNPROVEN] No confirmed view-record field supplies a viewport width/height.
// The caller must supply them; this is NOT a recovered engine argument path.
struct ViewportSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

struct ViewportOutcome {
    bool applied = false;
    bool transform_set = false;
    bool viewport_set = false;
};

ViewportOutcome apply_projection_viewport(ID3D9DeviceServices* device,
                                          const ViewportIdentity& identity,
                                          const ViewportSize& size,
                                          const Matrix4& projection) {
    (void)identity; // linked for provenance only; not an observed D3D9 argument
    ViewportOutcome outcome;
    if (device == nullptr) return outcome;                 // [POL] null device
    if (size.width == 0 || size.height == 0) return outcome;// [POL] zero size

    // [HYP] D3DTS_PROJECTION=3; [POL] transform-before-viewport order.
    outcome.transform_set = device->SetTransform(kD3dtsProjection, projection);
    Viewport9 vp; // [HYP] D3DVIEWPORT9 layout; [POL] X/Y/Z defaults
    vp.Width = size.width;
    vp.Height = size.height;
    outcome.viewport_set = device->SetViewport(vp);
    outcome.applied = outcome.transform_set && outcome.viewport_set;
    return outcome;
}

bool read_current_viewport(ID3D9DeviceServices* device, Viewport9& vp) {
    if (device == nullptr) return false; // [POL] null device
    return device->GetViewport(vp);
}

unsigned vtable_slot_set_transform() { return kVtableSlotSetTransform; }
unsigned vtable_slot_set_viewport() { return kVtableSlotSetViewport; }
unsigned vtable_slot_get_viewport() { return kVtableSlotGetViewport; }

} // namespace d3d9_viewport
} // namespace prototype_research
