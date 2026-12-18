#include "../light_ctor.cpp"

#include <cassert>
#include <cmath>
#include <cstdint>

using namespace prototype_research;

namespace {

struct RecordingServices : LightConstructorServices {
    int base_calls = 0;
    int decay_calls = 0;
    int set_mode_calls = 0;
    int finalize_calls = 0;
    std::uint32_t last_mode = 0xFFFFFFFFu;
    int order = 0;
    int base_order = -1;
    int decay_order = -1;
    int set_mode_order = -1;
    int finalize_order = -1;

    void construct_base(LightConstructorState&) override { base_order = order++; ++base_calls; }
    void construct_decay(LightConstructorState&) override { decay_order = order++; ++decay_calls; }
    void set_decay_mode(LightConstructorState&, std::uint32_t mode) override {
        set_mode_order = order++;
        ++set_mode_calls;
        last_mode = mode;
    }
    void finalize_decay(LightConstructorState&) override { finalize_order = order++; ++finalize_calls; }
};

float colour_u8(std::uint32_t packed, unsigned shift, float scale) {
    return static_cast<float>((packed >> shift) & 0xffu) * scale;
}

void assert_common_defaults(const LightConstructorState& s, const LightConstructorGlobals& g, std::uint32_t type) {
    assert(s.vtable == 0x10E5E8A8u);
    assert(s.raw_10 == 0 && s.raw_14 == 0 && s.raw_18 == 0);

    assert(s.color_c8[0] == colour_u8(g.packed_default_colour, 16, g.colour_scale));
    assert(s.color_c8[1] == colour_u8(g.packed_default_colour, 8, g.colour_scale));
    assert(s.color_c8[2] == colour_u8(g.packed_default_colour, 0, g.colour_scale));
    assert(s.color_c8[3] == colour_u8(g.packed_default_colour, 24, g.colour_scale));

    assert((s.vector_d8 == std::array<float, 3>{0.0f, 0.0f, 0.0f}));
    assert((s.vector_e4 == std::array<float, 3>{0.0f, 0.0f, g.one}));
    assert(s.raw_f0 == 0.0f && s.raw_f4 == g.one && s.raw_f8 == 0.0f);
    assert(s.raw_fc == g.one && s.raw_100 == 0.0f && s.raw_104 == 0.0f);

    assert(s.decay_constructed);
    assert(s.value_12c == g.half);
    assert(s.raw_11c == 0.0f);
    assert(s.raw_13c == 0.0f);
    assert(s.raw_134 == 0 && s.raw_138 == 0);
    assert(s.raw_140 == 0.0f && s.raw_144 == 0.0f);
    assert(s.raw_148 == g.one && s.raw_14c == g.one);
    assert(s.raw_150 == 0 && s.raw_154 == 0);
    assert(s.flag_158 == 1);
    assert(s.raw_160 == 0);
    assert(s.raw_164 == 0x400u);
    assert(s.raw_168 == 0.0f);
    assert(s.raw_16c == g.small_decay);
    assert(s.raw_170 == 0);
    assert(s.raw_178 == 0);
    assert(s.raw_180 == g.one && s.raw_184 == g.one);
    assert(s.raw_190 == 1);
    assert(s.flags_174 == 0xFFFFFFFFu);
    assert(s.raw_20c == 0xFFFFFFFFu);
    assert(s.type_18c == type);
    assert(s.user_data_210 == 0);
    assert(s.raw_214 == 0xFFFFu);
    assert(s.raw_216 == 0);
    assert(s.raw_15c == 0);

    assert(s.values_194_208[0] == g.one);
    for (std::size_t i = 1; i < s.values_194_208.size(); ++i) {
        assert(s.values_194_208[i] == 0.0f);
    }
}

} // namespace

int main() {
    LightConstructorGlobals g;
    g.packed_default_colour = 0xA1B2C3D4u; // force nontrivial unpacking
    g.colour_scale = 0.003921568859368563f; // DAT_10d98924 observed value
    g.one = 1.0f;
    g.half = 0.5f;
    g.small_decay = 9.999999747378752e-05f;
    g.two_pi = 6.2831854820251465f;
    g.neg_one = -1.0f;
    g.spot_outer = 1.0471975803375244f;
    g.spot_inner = 0.2617993950843811f;

    // Default (non-2/3/4): sets 0x120=two_pi, 0x124=0, and 0x128=1.0.
    {
        LightConstructorState s;
        RecordingServices svc;
        apply_light_constructor(s, 1u, g, svc);
        assert_common_defaults(s, g, 1u);
        assert(s.value_120 == g.two_pi);
        assert(s.value_124 == 0.0f);
        assert(s.raw_128 == g.one);
        assert(svc.base_calls == 1 && svc.decay_calls == 1);
        assert(svc.set_mode_calls == 1 && svc.finalize_calls == 1);
        assert(svc.last_mode == 0u);
        assert(svc.base_order == 0);
        assert(svc.decay_order == 1);
        assert(svc.set_mode_order == 2);
        assert(svc.finalize_order == 3);
    }

    // Type 2: 0x120 = -1.0, 0x124 = 0, 0x128 stays 0.
    {
        LightConstructorState s;
        RecordingServices svc;
        apply_light_constructor(s, 2u, g, svc);
        assert_common_defaults(s, g, 2u);
        assert(s.value_120 == g.neg_one);
        assert(s.value_124 == 0.0f);
        assert(s.raw_128 == 0.0f);
        assert(svc.set_mode_calls == 1 && svc.finalize_calls == 1);
        assert(svc.last_mode == 0u);
    }

    // Type 3: 0x120 = 2*pi, 0x124 = 0, 0x128 stays 0.
    {
        LightConstructorState s;
        RecordingServices svc;
        apply_light_constructor(s, 3u, g, svc);
        assert_common_defaults(s, g, 3u);
        assert(s.value_120 == g.two_pi);
        assert(s.value_124 == 0.0f);
        assert(s.raw_128 == 0.0f);
        assert(svc.set_mode_calls == 1 && svc.finalize_calls == 1);
    }

    // Type 4 (spot): 0x120 = pi/3, 0x124 = pi/12, own call path (early return).
    {
        LightConstructorState s;
        RecordingServices svc;
        apply_light_constructor(s, 4u, g, svc);
        assert_common_defaults(s, g, 4u);
        assert(s.value_120 == g.spot_outer);
        assert(s.value_124 == g.spot_inner);
        assert(s.raw_128 == 0.0f);
        assert(svc.base_calls == 1 && svc.decay_calls == 1);
        assert(svc.set_mode_calls == 1 && svc.finalize_calls == 1);
        assert(svc.last_mode == 0u);
        assert(svc.base_order == 0);
        assert(svc.decay_order == 1);
        assert(svc.set_mode_order == 2);
        assert(svc.finalize_order == 3);
    }

    return 0;
}
