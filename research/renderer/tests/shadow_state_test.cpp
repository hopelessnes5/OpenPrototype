#include "../shadow_state.cpp"
#include <cassert>

using namespace prototype_research;

struct Services : ShadowStateServices {
    std::uint8_t enabled = 1, apply_ok = 1;
    int enabled_calls = 0, unchanged_calls = 0, apply_calls = 0;
    std::uint32_t enabled_light = 0;
    std::uint32_t applied_light = 0;
    std::uint32_t applied_flag = 0;
    std::uint8_t is_enabled(std::uint32_t light) override { ++enabled_calls; enabled_light = light; return enabled; }
    void unchanged_enabled_pair() override { ++unchanged_calls; }
    std::uint8_t apply_spot_settings(std::uint32_t light, std::uint32_t flag) override {
        ++apply_calls; applied_light = light; applied_flag = flag; return apply_ok;
    }
};

int main() {
    ShadowState state{7, 1};
    Services s;
    set_spot_light(state, 0, 0, 0, s);
    assert(s.apply_calls == 0 && state.cached_light == 7);
    set_spot_light(state, 8, 2, 0, s);
    assert(s.enabled_calls == 0 && s.apply_calls == 0);
    s.enabled = 2;
    set_spot_light(state, 8, 1, 0, s);
    assert(s.enabled_calls == 1 && s.enabled_light == 8 && s.apply_calls == 0 && state.cached_light == 7);
    s.enabled = 1;
    set_spot_light(state, 7, 1, 0, s);
    assert(s.enabled_calls == 2 && s.unchanged_calls == 1 && s.apply_calls == 0);
    set_spot_light(state, 8, 1, 0, s);
    assert(s.apply_calls == 1 && s.applied_light == 8 && s.applied_flag == 1);
    assert(state.cached_light == 8 && state.cached_flag == 1);
    s.apply_ok = false;
    set_spot_light(state, 9, 1, 1, s);
    assert(state.cached_light == 0 && state.cached_flag == 0);
    s.apply_ok = 2;
    set_spot_light(state, 10, 0x101, 1, s);
    assert(s.applied_flag == 0x101 && state.cached_flag == 1);
    s.apply_ok = 0xff;
    set_spot_light(state, 11, 0, 1, s);
    assert(state.cached_light == 11 && state.cached_flag == 0);
    const int before = s.apply_calls;
    set_spot_light(state, 12, 0, 2, s);
    assert(s.apply_calls == before && state.cached_light == 11);
    set_spot_light(state, 12, 0x101, 0, s);
    assert(s.apply_calls == before + 1 && s.applied_flag == 1 && state.cached_light == 12);
    set_spot_light(state, 0, 0, 1, s);
    assert(s.apply_calls == before + 2 && s.applied_light == 0 && s.applied_flag == 0);
}
