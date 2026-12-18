#include "../light_selection.cpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <vector>

using namespace prototype_research;

int main() {
    DecayRange limited{1, 0.0f, 20.0f};
    DecayRange unbounded{0, 0.0f, 10000.0f};
    ProtoLightUserData cheap{1.0f, 1.0f, 1.0f, 1};
    ProtoLightUserData not_cheap{1.0f, 1.0f, 1.0f, 0};

    Light ambient{LightType::ambient, true, &unbounded, {0, 0, 0}, nullptr};
    Light directional_bounded{LightType::directional, true, &limited, {0, 0, 0}, nullptr};
    Light directional_unbounded{LightType::directional, true, &unbounded, {0, 0, 0}, nullptr};
    Light spot_light{LightType::spot, true, &limited, {0, 0, 0}, &cheap};
    Light point_near{LightType::point, true, &limited, {1, 0, 0}, &cheap};
    Light point_middle{LightType::point, true, &limited, {5, 0, 0}, nullptr};
    Light point_far{LightType::point, true, &limited, {10, 0, 0}, &cheap};
    Light point_not_cheap{LightType::point, true, &limited, {2, 0, 0}, &not_cheap};
    Light disabled{LightType::point, false, &limited, {0, 0, 0}, &cheap};

    std::vector<const Light*> at_18{&ambient, &spot_light, &point_far, &disabled, &directional_bounded};
    std::vector<const Light*> at_08{&point_near, &directional_unbounded, &point_middle, &point_not_cheap};

    LightList candidates, active, vertex;
    fill_light_selection(at_18, at_08, {0, 0, 0}, candidates, active, vertex);

    assert((candidates.entries == std::vector<const Light*>{&ambient, &spot_light, &point_far,
                                                            &directional_bounded, &point_near,
                                                            &directional_unbounded, &point_middle,
                                                            &point_not_cheap}));
    assert((active.entries == std::vector<const Light*>{&ambient, &spot_light, &directional_unbounded,
                                                        &point_far, &point_near, &point_middle,
                                                        &point_not_cheap}));
    assert((vertex.entries == std::vector<const Light*>{&point_near, &point_middle, &point_far}));

    // CollectLights uses bounded output storage. Each source pass stops when
    // it reaches an enabled candidate while full; the second pass still runs
    // after the first pass filled the list, and its return value is the final
    // buffer length on overflow.
    LightList bounded;
    bounded.capacity = 2;
    const int second_pass_count = collect_candidate_lights(
        {&ambient, &spot_light}, {&point_far, &point_near}, bounded);
    assert((bounded.entries == std::vector<const Light*>{&ambient, &spot_light}));
    assert(second_pass_count == 2);

    bounded.capacity = 1;
    const int one_slot_count = collect_candidate_lights(
        {&disabled, &ambient, &spot_light}, {&point_near}, bounded);
    assert((bounded.entries == std::vector<const Light*>{&ambient}));
    assert(one_slot_count == 1);

    bounded.capacity = 0;
    const int zero_capacity_count = collect_candidate_lights(
        {&disabled}, {&point_far}, bounded);
    assert(bounded.entries.empty());
    assert(zero_capacity_count == 0);

    bounded.capacity = 4;
    const int no_second_pass_additions = collect_candidate_lights(
        {&ambient, &spot_light}, {&disabled, &point_near}, bounded);
    assert((bounded.entries == std::vector<const Light*>{&ambient, &spot_light, &point_near}));
    assert(no_second_pass_additions == 1);

    bounded.capacity = 4;
    const int second_pass_addition_after_three_first_pass = collect_candidate_lights(
        {&ambient, &spot_light, &point_far}, {&point_near}, bounded);
    assert((bounded.entries == std::vector<const Light*>{&ambient, &spot_light, &point_far, &point_near}));
    assert(second_pass_addition_after_three_first_pass == 1);

    // PushBack drops entries when a list is full, it does not grow the list.
    candidates.capacity = 2;
    active.capacity = 3;
    vertex.capacity = 1;
    fill_light_selection(at_18, at_08, {0, 0, 0}, candidates, active, vertex);
    assert((candidates.entries == std::vector<const Light*>{&ambient, &spot_light}));
    assert((active.entries == std::vector<const Light*>{&ambient, &spot_light}));
    assert(vertex.entries.empty());

    // The engine keeps duplicated pointers; it never deduplicates the lists.
    candidates.capacity = selection_capacity;
    active.capacity = selection_capacity;
    vertex.capacity = selection_capacity;
    fill_light_selection({&point_far}, {&point_far}, {0, 0, 0}, candidates, active, vertex);
    assert((candidates.entries == std::vector<const Light*>{&point_far, &point_far}));
    assert((active.entries == std::vector<const Light*>{&point_far, &point_far}));
    assert((vertex.entries == std::vector<const Light*>{&point_far, &point_far}));

    // More than 32 pairs: the original takes the quicksort branch of std::sort
    // instead of the insertion-sort-only path.
    std::vector<Light> many(200);
    std::vector<const Light*> many_pointers;
    for (std::size_t i = 0; i < many.size(); ++i) {
        const float distance = static_cast<float>(many.size() - i);
        many[i] = Light{LightType::point, true, &limited, {distance, 0, 0}, &cheap};
        many_pointers.push_back(&many[i]);
    }
    fill_light_selection(many_pointers, {}, {0, 0, 0}, candidates, active, vertex);
    assert(vertex.entries.size() == many.size());
    for (std::size_t i = 1; i < vertex.entries.size(); ++i) {
        assert(vertex.entries[i - 1]->position.x < vertex.entries[i]->position.x);
    }

    return 0;
}
