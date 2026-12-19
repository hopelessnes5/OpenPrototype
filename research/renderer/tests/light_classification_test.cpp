#include "../light_classification.cpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using namespace prototype_research::light_classification;

namespace {

// Call codes keep the observed ordering explicit without needing <string>.
enum CallCode {
    call_allocate = 1,
    call_base = 2,
    call_decay = 3,
    call_set_mode = 4,
    call_finalize = 5,
    call_colour = 6,
    call_values = 7,
    call_enable = 8,
};

struct RecordingServices : LightClassificationServices {
    std::vector<int> calls;
    std::uint32_t allocated_bytes = 0;
    std::uint32_t last_mode = 0xFFFFFFFFu;
    int set_mode_calls = 0;
    int finalize_calls = 0;
    Vec4 last_colour{};
    Vec3 last_values{};
    bool last_enable = false;

    void allocate(std::uint32_t bytes) override {
        calls.push_back(call_allocate);
        allocated_bytes = bytes;
    }
    void construct_base() override { calls.push_back(call_base); }
    void construct_decay() override { calls.push_back(call_decay); }
    void set_decay_mode(std::uint32_t mode) override {
        calls.push_back(call_set_mode);
        last_mode = mode;
        ++set_mode_calls;
    }
    void finalize_decay() override {
        calls.push_back(call_finalize);
        ++finalize_calls;
    }
    void set_colour(Vec4 value) override {
        calls.push_back(call_colour);
        last_colour = value;
    }
    void set_values_194(Vec3 value) override {
        calls.push_back(call_values);
        last_values = value;
    }
    void set_enable(bool value) override {
        calls.push_back(call_enable);
        last_enable = value;
    }
};

struct ScriptedStream : LightContentStream {
    std::vector<std::uint32_t> words;
    std::size_t index = 0;
    std::uint8_t length_byte = 0;
    std::size_t skipped = 0;

    explicit ScriptedStream(std::vector<std::uint32_t> w) : words(std::move(w)) {}

    std::uint8_t read_length_byte() override { return length_byte; }
    void skip(std::size_t byte_count) override { skipped += byte_count; }
    std::uint32_t read_u32() override {
        assert(index < words.size());
        return words[index++];
    }
};

bool same(const Vec4& a, const Vec4& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

void assert_ctor_common(const LightFields& f, const ClassificationGlobals& g,
                        LightClass type) {
    assert(f.enable_158);
    assert(f.type_18c == type);
    assert(f.user_data_210 == nullptr);
    assert(f.colour_c8.x == static_cast<float>((g.ctor_default_colour >> 16) & 0xFFu) * g.colour_scale);
    assert(f.colour_c8.y == static_cast<float>((g.ctor_default_colour >> 8) & 0xFFu) * g.colour_scale);
    assert(f.colour_c8.z == static_cast<float>(g.ctor_default_colour & 0xFFu) * g.colour_scale);
    assert(f.colour_c8.w == static_cast<float>((g.ctor_default_colour >> 24) & 0xFFu) * g.colour_scale);
    assert(f.position_d8.x == 0.0f && f.position_d8.y == 0.0f && f.position_d8.z == 0.0f);
}

} // namespace

int main() {
    ClassificationGlobals g;
    g.ctor_default_colour = 0xA1B2C3D4u; // nontrivial byte unpacking
    g.colour_scale = 0.003921568859368563f; // DAT_10d98924
    g.one = 1.0f;
    g.half = 0.5f;
    g.small_decay = 9.999999747378752e-05f;
    g.two_pi = 6.2831854820251465f;
    g.neg_one = -1.0f;
    g.spot_outer = 1.0471975803375244f;
    g.spot_inner = 0.2617993950843811f;
    g.initial_position_w = 1.0000000116860974e-7f;

    // Loader mapping: observed branches plus the default for all other words.
    assert(map_stream_type(0u) == LightClass::one);
    assert(map_stream_type(1u) == LightClass::three);
    assert(map_stream_type(2u) == LightClass::two);
    assert(map_stream_type(3u) == LightClass::four);
    assert(map_stream_type(4u) == LightClass::one);
    assert(map_stream_type(0xFFFFFFFFu) == LightClass::one);

    // Constructor tail: types 2/3/4 and the default path (1 or raw oddities).
    {
        LightFields f;
        RecordingServices svc;
        TypedDefaults t = apply_constructor_defaults(f, LightClass::one, g, svc);
        assert_ctor_common(f, g, LightClass::one);
        assert(t.cone_120 == g.two_pi && t.cone_124 == 0.0f);
        assert(f.colour_factor_128 == g.one && t.colour_factor_128 == g.one);
        assert(!t.spot_early_return);
        assert((svc.calls == std::vector<int>{call_base, call_decay, call_set_mode, call_finalize}));
        assert(svc.last_mode == 0u && svc.set_mode_calls == 1 && svc.finalize_calls == 1);
    }
    {
        LightFields f;
        RecordingServices svc;
        TypedDefaults t = apply_constructor_defaults(f, LightClass::two, g, svc);
        assert_ctor_common(f, g, LightClass::two);
        assert(t.cone_120 == g.neg_one && t.cone_124 == 0.0f);
        assert(f.colour_factor_128 == 0.0f && t.colour_factor_128 == 0.0f);
        assert(!t.spot_early_return);
    }
    {
        LightFields f;
        RecordingServices svc;
        TypedDefaults t = apply_constructor_defaults(f, LightClass::three, g, svc);
        assert_ctor_common(f, g, LightClass::three);
        assert(t.cone_120 == g.two_pi && t.cone_124 == 0.0f);
        assert(f.colour_factor_128 == 0.0f);
        assert(!t.spot_early_return);
    }
    {
        LightFields f;
        RecordingServices svc;
        TypedDefaults t = apply_constructor_defaults(f, LightClass::four, g, svc);
        assert_ctor_common(f, g, LightClass::four);
        assert(t.cone_120 == g.spot_outer && t.cone_124 == g.spot_inner);
        assert(f.colour_factor_128 == 0.0f);
        assert(t.spot_early_return);
        assert((svc.calls == std::vector<int>{call_base, call_decay, call_set_mode, call_finalize}));
        assert(svc.set_mode_calls == 1 && svc.finalize_calls == 1);
    }
    {
        // The loader ever passes 1/2/3/4, but any other raw word maps to 1 and
        // takes the default tail. With an all-ones packed default all four
        // colour components are exactly 1.0.
        ClassificationGlobals all_ones = g;
        all_ones.ctor_default_colour = 0xFFFFFFFFu;
        LightFields f;
        RecordingServices svc;
        TypedDefaults t = apply_constructor_defaults(
            f, map_stream_type(99u), all_ones, svc);
        assert(t.cone_120 == g.two_pi && t.cone_124 == 0.0f);
        assert(f.colour_factor_128 == g.one);
        assert(f.colour_c8.x == 1.0f && f.colour_c8.y == 1.0f);
        assert(f.colour_c8.z == 1.0f && f.colour_c8.w == 1.0f);
    }

    // Full header chain: raw type 3 -> ctor type 4, streamed colour/enable
    // overrides the constructor defaults, enable word 0 disables the light.
    {
        ScriptedStream stream({0xDEADBEEFu, 3u, 0x10203040u, 7u, 8u, 9u, 0u});
        stream.length_byte = 3;
        LightFields f;
        RecordingServices svc;
        LoadedHeader h = load_classification_header(stream, g, f, svc);
        assert(h.raw_type_word == 3u && h.mapped_type == LightClass::four);
        assert(h.ctor_tail.spot_early_return);
        assert(f.type_18c == LightClass::four);
        assert(!f.enable_158 && !svc.last_enable);
        assert(same(f.colour_c8, unpack_colour(0x10203040u, g.colour_scale)));
        assert(same(svc.last_colour, f.colour_c8));
        assert(svc.last_values.x == 7.0f && svc.last_values.y == 8.0f &&
               svc.last_values.z == 9.0f);
        assert(svc.allocated_bytes == 0x228u);
        assert(stream.skipped == 4u); // 3 name bytes plus the NUL
        assert(stream.index == stream.words.size());
        assert((svc.calls == std::vector<int>{call_allocate, call_base, call_decay,
                                              call_set_mode, call_finalize, call_colour,
                                              call_values, call_enable}));
        SelectionRouting r = classify_for_selection(f);
        assert(!r.first_active && !r.point_pass && !r.vertex);
    }

    // Any nonzero enable word, not just 1, turns the flag on (SETNZ).
    for (std::uint32_t word : {1u, 2u, 0xFFFFFFFFu}) {
        ScriptedStream stream({0u, 3u, 0x01020304u, 0u, 0u, 0u, word});
        LightFields f;
        RecordingServices svc;
        load_classification_header(stream, g, f, svc);
        assert(f.enable_158 && svc.last_enable);
        SelectionRouting r = classify_for_selection(f);
        assert(r.first_active && !r.point_pass && !r.vertex); // raw 3 -> type four
    }

    // Enable gate applies before the +0x18C split; user-data cheap flag only
    // decides the third (vertex) list for type 3.
    DecayKind limited{1};
    DecayKind unbounded{0};
    UserDataLayout cheap{2.0f, 3.0f, 4.0f, 1};
    UserDataLayout not_cheap{2.0f, 3.0f, 4.0f, 0};

    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::four;
        f.decay_108 = &limited;
        f.user_data_210 = &cheap;
        SelectionRouting r = classify_for_selection(f);
        assert(r.first_active && !r.point_pass && !r.vertex);
    }
    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::three;
        f.decay_108 = &limited;
        f.user_data_210 = nullptr;
        SelectionRouting r = classify_for_selection(f);
        assert(!r.first_active && r.point_pass && r.vertex);
    }
    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::three;
        f.decay_108 = &limited;
        f.user_data_210 = &not_cheap;
        SelectionRouting r = classify_for_selection(f);
        assert(!r.first_active && r.point_pass && !r.vertex);
    }
    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::one;
        f.decay_108 = &unbounded;
        SelectionRouting r = classify_for_selection(f);
        assert(r.first_active && !r.point_pass && !r.vertex);
    }
    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::two;
        f.decay_108 = &unbounded;
        SelectionRouting r = classify_for_selection(f);
        assert(r.first_active && !r.point_pass && !r.vertex);
    }
    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::two;
        f.decay_108 = &limited;
        SelectionRouting r = classify_for_selection(f);
        assert(!r.first_active && !r.point_pass && !r.vertex);
    }
    {
        LightFields f;
        f.enable_158 = true;
        f.type_18c = LightClass::one;
        f.decay_108 = nullptr;
        SelectionRouting r = classify_for_selection(f);
        assert(!r.first_active && !r.point_pass && !r.vertex);
    }

    // Intensity/user-data reads and their boundaries.
    assert(intensity_scale(nullptr, 0, g.one) == g.one);
    assert(intensity_scale(&cheap, 0, g.one) == 3.0f);   // user data +0xC
    assert(intensity_scale(&cheap, 1, g.one) == 2.0f);   // user data +0x8
    assert(intensity_scale(&cheap, 2, g.one) == g.one);   // other mode
    assert(intensity_scale(&cheap, -1, g.one) == g.one);
    assert(range_scale(nullptr, g.one) == g.one);
    assert(range_scale(&cheap, g.one) == 4.0f);          // user data +0x10
    assert(position_w(&unbounded, 20.0f, g.initial_position_w) == g.initial_position_w);
    assert(position_w(nullptr, 20.0f, g.initial_position_w) == g.initial_position_w);
    assert(position_w(&limited, 20.0f, g.initial_position_w) == 1.0f / (20.0f * 20.0f));

    // Colour fourth component (+0xD4) multiplies each channel; output w is 1.
    LightFields lit;
    lit.enable_158 = true;
    lit.colour_c8 = unpack_colour(0xA1B2C3D4u, g.colour_scale);
    lit.user_data_210 = &cheap;
    const float w = lit.colour_c8.w;
    Vec4 out0 = lit_colour(lit, 0, g.one, g.one);
    assert(out0.x == lit.colour_c8.x * w * 3.0f);
    assert(out0.y == lit.colour_c8.y * w * 3.0f);
    assert(out0.z == lit.colour_c8.z * w * 3.0f);
    assert(out0.w == g.one);
    Vec4 out1 = lit_colour(lit, 1, g.one, g.one);
    assert(out1.x == lit.colour_c8.x * w * 2.0f);
    Vec4 out_default = lit_colour(lit, 9, g.one, g.one);
    assert(out_default.x == lit.colour_c8.x * w * g.one);
    lit.user_data_210 = nullptr;
    Vec4 out_null = lit_colour(lit, 0, g.one, g.one);
    assert(out_null.y == lit.colour_c8.y * w * g.one);
    lit.colour_c8.w = 0.0f;
    Vec4 out_zero_w = lit_colour(lit, 0, g.one, g.one);
    assert(out_zero_w.x == 0.0f && out_zero_w.z == 0.0f && out_zero_w.w == g.one);

    return 0;
}
