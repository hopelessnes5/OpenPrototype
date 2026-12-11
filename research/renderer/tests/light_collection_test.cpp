#include "../light_collection.cpp"
#include <cassert>

using namespace prototype_research;

struct FakeEngine : EngineServices {
    Light* rejected_userdata = nullptr;
    ProtoLightUserData rejected{0};
    const ProtoLightUserData* try_cast_proto_userdata(Light& light) override {
        return &light == rejected_userdata ? &rejected : nullptr;
    }
    void order_distance_entries(std::vector<DistanceEntry>& pairs) override {
        sort_small_finite_distance_entries(pairs);
    }
};

int main() {
    Light point_far{3, 1, {10, 0, 0}, 1};
    Light point_near{3, 1, {2, 0, 0}, 1};
    Light spot{4, 1, {0, 0, 0}, 1};
    Light type1_zero{1, 0, {0, 0, 0}, 1};
    Light type2_nonzero{2, 1, {0, 0, 0}, 1};
    Light disabled{3, 1, {1, 0, 0}, 0};
    initialize_collection_flag(disabled);
    assert(disabled.enabled_158 == 1);
    set_collection_flag(disabled, 0x80);
    copy_collection_flag(type2_nonzero, disabled);
    assert(type2_nonzero.enabled_158 == 0x80);
    set_collection_flag(disabled, 0);
    FakeEngine engine;
    SourceLists sources{{&point_far, &disabled, &spot}, {&type2_nonzero, &point_near, &type1_zero}};
    Lists lists{{}, {}, {}, 8, 8, 8};
    collect_frame_lights(lists, sources, {0, 0, 0}, engine);
    assert((lists.second == std::vector<Light*>{&spot, &type1_zero, &point_far, &point_near}));
    assert((lists.third == std::vector<Light*>{&point_near, &point_far}));

    engine.rejected_userdata = &point_near;
    lists.second_capacity = 1;
    collect_frame_lights(lists, sources, {0, 0, 0}, engine);
    assert((lists.second == std::vector<Light*>{&spot}));
    assert((lists.third == std::vector<Light*>{&point_far}));

    lists.first_capacity = 2;
    collect_frame_lights(lists, sources, {0, 0, 0}, engine);
    assert((lists.first == std::vector<Light*>{&point_far, &spot}));

    sources = {{&point_far}, {&point_far}};
    lists.first_capacity = 8;
    collect_frame_lights(lists, sources, {0, 0, 0}, engine);
    assert((lists.first == std::vector<Light*>{&point_far, &point_far}));

    std::vector<DistanceEntry> equal{{&point_far, 1}, {&point_near, 1}, {&spot, 0}};
    sort_small_finite_distance_entries(equal);
    assert(equal[0].light == &spot && equal[1].light == &point_far && equal[2].light == &point_near);
}
