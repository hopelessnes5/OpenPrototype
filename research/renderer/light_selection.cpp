// Readable behavioural reconstruction of pure3d::LightSelection::Fill,
// prototypeenginef.dll D331, 0x10718B30, and of the out-of-line sort it calls.
// Image base 0x10000000. This is a research model, not the original source,
// an ABI overlay, or something to inject into the game.
//
// Primary evidence in this repository:
//   research/renderer/evidence/light-sort.txt          (0x10718A00, 0x10718740)
//   research/renderer/evidence/light-large-sort.txt    (0x10718390, 0x10718290, 0x10718970)
//   research/renderer/evidence/light-order-camera.txt  (0x10718740)
//   research/renderer/evidence/light-collection-asm.txt (0x10718B30 instructions)
// Cross-reference for names and for identifying the sort (same DLL SHA-256):
//   prototype_decomp/src/code/pure3d/lighting/src/lightselection.cpp
//   prototype_decomp/src/code/pure3d/lightselection.h
//   prototype_decomp/src/code/pure3d/light.h
// No code was copied from that project; the names are still hypotheses until
// checked against our own instructions, and the semantics are only proven for
// the D331 build.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace prototype_research {

// LightType values observed in the field at +0x18C. In prototype_decomp they
// are named TYPE_AMBIENT=1, TYPE_DIRECTIONAL=2, TYPE_POINT=3, TYPE_SPOT=4.
enum class LightType : std::uint32_t {
    ambient = 1,
    directional = 2,
    point = 3,
    spot = 4,
};

struct Vec3 { float x, y, z; };

// The colour at +0xC8 is stored as four floats: red, green, blue and the
// fourth component that the lit passes multiply into each channel.
struct Vec4 { float x, y, z, w; };

// 0x107584D0 returns the decay object; 0x10758B10 reads its kind. Kind 0
// makes 0x10758B50 (GetRange) return the default 10000. The "unlimited"
// branch of Fill/vertex upload is a separate decision taken by the callers.
// Instruction check: GetRange reads +8, 0x10758B20 reads +4.
struct DecayRange {
    int kind;                    // +0
    float second_range{0.0f};    // +4, 0x10758B20
    float range{10000.0f};       // +8, 0x10758B50
};

// GetUserData at 0x107582A0, dynamic_cast in 0x10718B30. The fourth member
// is the "cheap" flag used by the vertex-light branch. Offsets were checked
// against 0x10717990 and 0x107179D0: scale mode 1 reads +0x8, mode 0 +0xC,
// and the range scale reads +0x10.
struct ProtoLightUserData {
    float intensity_mode1;      // +0x8
    float intensity_mode0;      // +0xC
    float range_scale;          // +0x10
    std::int32_t cheap;         // +0x18
};

// Only the members the reconstructed pass code reads. Names describe observed
// roles; this is not an ABI declaration.
struct Light {
    LightType type;             // +0x18C
    bool flag_158;              // +0x158, read by 0x107582C0 in CollectLights
    DecayRange* decay;          // +0x108 through GetDecay
    Vec3 position;              // +0xD8 through GetPosition
    const ProtoLightUserData* user_data; // +0x210 through GetUserData
    Vec4 color{0.0f, 0.0f, 0.0f, 0.0f}; // +0xC8 through GetColour
};

// 0x107179D0. DAT_10D946E0 (modelled by the caller) is the default when there
// is no user data or the mode is neither 0 nor 1.
float intensity_scale(const Light& light, int scale_mode, float default_scale) {
    if (light.user_data == nullptr) return default_scale;
    if (scale_mode == 0) return light.user_data->intensity_mode0;
    if (scale_mode == 1) return light.user_data->intensity_mode1;
    return default_scale;
}

bool has_unlimited_decay(const Light& light) {
    return light.decay != nullptr && light.decay->kind == 0;
}

bool is_cheap_point_light(const Light& light) {
    return light.type == LightType::point &&
           (light.user_data == nullptr || light.user_data->cheap == 1);
}

// The three selection lists of 0x10718830 are arrays of 1024 pointers.
// LightList::PushBack silently drops an entry when the list is full; the
// temporary distance array is ArrayFixed<LightDistance, 1024> (8192 bytes).
constexpr std::size_t selection_capacity = 1024;
constexpr std::size_t distance_capacity = 1024;

struct LightList {
    std::vector<const Light*> entries;
    std::size_t capacity = selection_capacity;

    void clear() { entries.clear(); }

    void push_back(const Light* light) {
        if (entries.size() < capacity) entries.push_back(light);
    }
};

// A selected light and its squared-free, near-to-far distance. The binary
// stores a pointer and a float in each 8-byte pair; operator< compares only
// the float, exactly as the comparator used by std::sort in 0x10718B30.
struct LightDistance {
    const Light* light;
    float distance;
};

bool operator<(const LightDistance& a, const LightDistance& b) {
    return a.distance < b.distance;
}

float distance_from_eye(const Vec3& eye, const Light& light) {
    // The binary reads the eye from the selected source's +0xC0/+0xC4/+0xC8
    // (context+8, or context+4 when +8 is null) and computes dz*dz+dy*dy+dx*dx.
    const float dx = eye.x - light.position.x;
    const float dy = eye.y - light.position.y;
    const float dz = eye.z - light.position.z;
    return std::sqrt(dz * dz + dy * dy + dx * dx);
}

// One pass of CollectLights (0x107565C0 or the second half of 0x10756630).
// A full output buffer is detected only when an enabled light is encountered;
// the binary then returns its current length, not the number skipped.
int append_enabled_candidates(const std::vector<const Light*>& source,
                              LightList& candidates) {
    const std::size_t begin_size = candidates.entries.size();
    for (const Light* light : source) {
        if (!light->flag_158) continue;
        if (candidates.entries.size() == candidates.capacity)
            return static_cast<int>(candidates.entries.size());
        candidates.entries.push_back(light);
    }
    return static_cast<int>(candidates.entries.size() - begin_size);
}

// The first pass reads owner +0x18/+0x1C; the second reads +0x08/+0x0C.
// 0x10756630 ignores the first pass's count and returns the second pass's
// count (or current buffer length if that pass encounters a full buffer).
// Duplicated pointers are kept by the engine.
int collect_candidate_lights(const std::vector<const Light*>& at_18,
                             const std::vector<const Light*>& at_08,
                             LightList& candidates) {
    candidates.clear();
    append_enabled_candidates(at_18, candidates);
    return append_enabled_candidates(at_08, candidates);
}

// Reconstruction of 0x10718B30. The first pass takes spots and lights with
// no range limit (ambient or directional); the second takes point lights;
// the third takes cheap point lights and orders them by distance from the
// eye. The call at 0x10718B02 is std::sort<LightDistance*> in the VC8 STL:
// 0x10718A00 is std::_Sort, 0x10718740 is std::_Insertion_sort1,
// 0x10718290/0x10718970 are std::_Make_heap/std::_Sort_heap and
// 0x10718000/0x10718200 are std::_Med3/std::_Median.
//
// This model uses the standard library deliberately: the original called the
// standard library too. It does not claim that every branch of the instantiated
// template was checked instruction by instruction against our DLL.
void fill_light_selection(const std::vector<const Light*>& at_18,
                          const std::vector<const Light*>& at_08,
                          const Vec3& eye,
                          LightList& candidates,
                          LightList& active,
                          LightList& vertex) {
    collect_candidate_lights(at_18, at_08, candidates);
    active.clear();
    vertex.clear();

    for (const Light* light : candidates.entries) {
        const bool spot = light->type == LightType::spot;
        const bool unlimited = has_unlimited_decay(*light) &&
            (light->type == LightType::ambient || light->type == LightType::directional);
        if (spot || unlimited) active.push_back(light);
    }
    for (const Light* light : candidates.entries) {
        if (light->type == LightType::point) active.push_back(light);
    }

    std::vector<LightDistance> sorted;
    sorted.reserve(distance_capacity);
    for (const Light* light : candidates.entries) {
        if (!is_cheap_point_light(*light)) continue;
        if (sorted.size() == distance_capacity) break;
        sorted.push_back({light, distance_from_eye(eye, *light)});
    }
    std::sort(sorted.begin(), sorted.end());

    for (const LightDistance& entry : sorted) vertex.push_back(entry.light);
}

} // namespace prototype_research
