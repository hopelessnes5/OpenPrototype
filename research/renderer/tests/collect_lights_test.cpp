#include "../collect_lights.cpp"

#include <cassert>
#include <cstddef>

using namespace prototype_research;

int main() {
    DecayRange decay{0, 0.0f, 10000.0f};
    Light a{LightType::ambient, true, &decay, {0, 0, 0}, nullptr};
    Light b{LightType::point, false, &decay, {0, 0, 0}, nullptr};
    Light c{LightType::point, true, &decay, {0, 0, 0}, nullptr};
    Light d{LightType::directional, true, &decay, {0, 0, 0}, nullptr};

    LightOwner owner{{&a, &b, &c}, {&d, &a}};

    // 0x107565C0: only the +0x18 array, only lights with byte +0x158 set.
    LightArray first = make_light_array(4);
    assert(collect_from_at_18(owner, first) == 2);
    assert(first.count() == 2);
    assert(first.data[0] == &a && first.data[1] == &c);

    // 0x10756630 calls the first pass itself, then appends the +0x08 array
    // to the same header. Its return value counts only the second pass.
    LightArray both = make_light_array(4);
    assert(collect_from_at_08(owner, both) == 2);
    assert(both.count() == 4);
    assert(both.data[0] == &a && both.data[1] == &c);
    assert(both.data[2] == &d && both.data[3] == &a);

    // A full array returns its current count and stops the pass immediately.
    LightArray small = make_light_array(3);
    const std::size_t second = collect_from_at_08(owner, small);
    assert(second == 3);
    assert(small.count() == 3);
    assert(small.data[0] == &a && small.data[1] == &c && small.data[2] == &d);

    // Empty sources and a full array at entry are no-ops for the counts.
    LightOwner empty;
    LightArray none = make_light_array(2);
    assert(collect_from_at_18(empty, none) == 0);
    assert(collect_from_at_08(empty, none) == 0);
    assert(none.count() == 0);

    LightArray already_full = make_light_array(1);
    already_full.end = 1;
    already_full.data[0] = &b;
    assert(collect_from_at_18(owner, already_full) == 1);
    assert(already_full.data[0] == &b);

    // The enable byte is the only filter: both type and decay are ignored.
    LightOwner types{{&c, &d}, {}};
    LightArray typed = make_light_array(2);
    assert(collect_from_at_08(types, typed) == 0);
    assert(typed.count() == 2 && typed.data[0] == &c && typed.data[1] == &d);

    return 0;
}
