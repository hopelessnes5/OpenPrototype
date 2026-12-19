// Behavioural reconstruction of prototypeenginef.dll D331, FUN_10718B30.
// Image base 0x10000000; source evidence:
// research/renderer/evidence/light-sort.txt and light-helpers.txt.
// This is a readable research model, not the original game source or an ABI overlay.
// It must not be injected into the game. Names describe observed roles, not proven types.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace prototype_research {

struct Vec3 { float x, y, z; };

// These members model observed accesses. They do not describe an in-memory layout.
struct Light {
    std::uint32_t kind_18c;
    std::uint32_t value_108;
    Vec3 xyz_d8;
    std::uint8_t enabled_158;
};

// Partial state reconstruction, not complete constructors. FUN_1075A900 and
// FUN_1075AFB0 initialize byte +0x158 to 1. FUN_1075AC10 copies that byte
// from the source object. FUN_107582B0 stores the caller-supplied byte as-is.
void initialize_collection_flag(Light& light) { light.enabled_158 = 1; }
void copy_collection_flag(Light& destination, const Light& source) {
    destination.enabled_158 = source.enabled_158;
}
void set_collection_flag(Light& light, std::uint8_t value) { light.enabled_158 = value; }

struct DistanceEntry { Light* light; float distance; };
struct ProtoLightUserData { std::uint32_t field_18; }; // semantic model, not ABI layout

// FUN_10718740, used for ranges of 2..32 pairs by FUN_10718A00.
// For finite values this insertion sort orders near-to-far and keeps equal keys
// in their input order. Large ranges use a different path; unordered floating
// point values and their exact x86 COMISS behaviour are outside this model.
void sort_small_finite_distance_entries(std::vector<DistanceEntry>& pairs) {
    for (std::size_t i = 1; i < pairs.size(); ++i) {
        const DistanceEntry current = pairs[i];
        std::size_t at = i;
        while (at > 0 && current.distance < pairs[at - 1].distance) {
            pairs[at] = pairs[at - 1];
            --at;
        }
        pairs[at] = current;
    }
}

// The caller supplies helpers whose actual implementations or ABI are unresolved.
struct EngineServices {
    virtual ~EngineServices() = default;
    // Actual binary: GetUserData at 0x107582A0 returns *(light+0x210),
    // then __RTDynamicCast to ProtoLightUserData. Null or field +0x18 == 1 passes.
    virtual const ProtoLightUserData* try_cast_proto_userdata(Light& light) = 0;
    // 0x10718AF0 forwards (Light*, float distance) pairs to 0x10718A00.
    // 0x10718740 confirms ascending insertion order for finite distances on
    // ranges of up to 32 entries. Large-range ordering and NaN behaviour,
    // including tie ordering across sort paths, are not fully verified.
    virtual void order_distance_entries(std::vector<DistanceEntry>& pairs) = 0;
};

struct Lists {
    std::vector<Light*> first;      // engine begin/end at manager +0x04/+0x08
    std::vector<Light*> second;     // begin/end/capacity at +0x14/+0x18/+0x1C
    std::vector<Light*> third;      // begin/end/capacity at +0x24/+0x28/+0x2C
    std::size_t first_capacity;
    std::size_t second_capacity;
    std::size_t third_capacity;
};

struct SourceLists {
    // The array at owner +0x18/+0x1C is visited first (FUN_107565C0).
    std::vector<Light*> at_18;
    // Then the array at owner +0x08/+0x0C (FUN_10756630).
    std::vector<Light*> at_08;
};

// Source vectors and destination headers are assumed valid. FUN_107582C0
// reads the byte at light+0x158; the original does not deduplicate pointers.
void populate_first_list(const SourceLists& sources, Lists& lists) {
    for (Light* light : sources.at_18) {
        if (!light->enabled_158) continue;
        if (lists.first.size() == lists.first_capacity) break;
        lists.first.push_back(light);
    }
    for (Light* light : sources.at_08) {
        if (!light->enabled_158) continue;
        if (lists.first.size() == lists.first_capacity) break;
        lists.first.push_back(light);
    }
}

// Captures the branch and ordering logic without asserting the opaque engine ABI.
void collect_frame_lights(Lists& lists, const SourceLists& sources,
                          const Vec3& context_xyz, EngineServices& services) {
    lists.first.clear();
    lists.second.clear();
    lists.third.clear();
    populate_first_list(sources, lists);

    for (Light* light : lists.first) {
        // 0x107584D0 returns light+0x108; 0x10758B10 dereferences that address.
        const bool allow_kind_1_or_2 = light->value_108 == 0 &&
            (light->kind_18c == 1 || light->kind_18c == 2);
        if ((light->kind_18c == 4 || allow_kind_1_or_2) &&
            lists.second.size() < lists.second_capacity) {
            lists.second.push_back(light);
        }
    }
    for (Light* light : lists.first) {
        if (light->kind_18c == 3 && lists.second.size() < lists.second_capacity)
            lists.second.push_back(light);
    }
    for (Light* light : lists.first) {
        if (light->kind_18c != 3) continue;
        const auto* user_data = services.try_cast_proto_userdata(*light);
        if ((!user_data || user_data->field_18 == 1) && lists.third.size() < lists.third_capacity)
            lists.third.push_back(light);
    }

    // The binary uses an 8192-byte temporary pair buffer; on x86 this holds
    // up to 1024 pairs of a 4-byte pointer and a float. The Ghidra output has
    // an alloca warning, so verify the bound against instructions before reuse.
    constexpr std::size_t inferred_max_pairs = 1024;
    std::vector<DistanceEntry> pairs;
    for (Light* light : lists.third) {
        if (pairs.size() >= inferred_max_pairs) break;
        // 0x10758340 returns light+0xD8. Context XYZ comes from
        // *(context+4) + 0xC0/+0xC4/+0xC8. World-space meaning is not yet proven.
        const float dx = context_xyz.x - light->xyz_d8.x;
        const float dy = context_xyz.y - light->xyz_d8.y;
        const float dz = context_xyz.z - light->xyz_d8.z;
        pairs.push_back({light, std::sqrt(dx * dx + dy * dy + dz * dz)});
    }
    services.order_distance_entries(pairs);
    lists.third.clear();
    for (const DistanceEntry& pair : pairs) {
        if (lists.third.size() >= lists.third_capacity) break;
        lists.third.push_back(pair.light);
    }
}
} // namespace prototype_research
