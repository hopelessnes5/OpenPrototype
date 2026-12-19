// Readable behavioural model of the light classification chain in
// prototypeenginef.dll D331 (image base 0x10000000):
//   content stream -> type mapping -> Light constructor -> field setters
//   -> enable/type/user-data fields read by light selection and lit upload.
//
// Research model only: not the original source, not an ABI/overlay declaration
// and not code for injection into the game. All values come from injected
// globals/services; the DLL numbers noted in comments are observations from
// OUR evidence, not assumed constants.
//
// CONFIRMED by our instructions / data (addresses in prototypeenginef.dll):
//   Loader head  0x10B9ACEC..0x10B9AD22 : one-byte name length, then that many
//                 name bytes plus a NUL (evidence/light_type_loader_head_asm.txt
//                 and research/renderer/light_type_origin.ru.md).
//   Type mapping 0x10B9AD68..0x10B9AD95 : raw 1->3, 2->2, 3->4, else->1;
//                 0x10B9AD95..0x10B9ADB0 : alloc 0x228 (0x106E2930),
//                 ctor 0x1075AFB0(mapped_type).
//   Colour/enable 0x10B9ADD9..0x10B9AECE : packed colour word -> 0x107582D0,
//                 three words -> 0x107584F0, enable word != 0 -> 0x107582B0.
//   Constructor   0x1075B116 : +0x158 = 1; 0x1075AFD8..0x1075B031 :
//                 +0xC8..+0xD4 from DAT_111bba24..27 * DAT_10d98924;
//                 0x1075B263 : +0x18C = type argument; 0x1075B26C : +0x210 = 0;
//                 0x1075B293/2A5/2D8/2E2 : type tail at +0x120/+0x124/+0x128.
//                 Evidence: evidence/light_ctor_asm.txt, light_ctor_rea.txt.
//   Setters       0x107582D0 writes +0xC8..+0xD4; 0x107582B0 writes +0x158;
//                 GetUserData 0x107582A0 reads +0x210 (evidence/light-field-
//                 methods.txt, userdata_assignment.cpp).
//   Enable filter evidence/light-158-instructions.txt (0x107582C0 getter).
//   Selection     0x10718B85 (+0x18C == 4); 0x10718BA3..C4 (1/2 with decay
//                 kind 0); 0x10718BF8 (type 3 second pass); 0x10718C35..C78
//                 (type 3, user-data +0x18 == 1 or no user data). Evidence:
//                 evidence/light-collection-asm.txt; independent spot check
//                 0x107665B0 in evidence/pddi_light_batch_asm.txt.
//   Lit upload    0x10717C60 : colour components * fourth component (+0xD4)
//                 * intensity scale, fourth output = DAT_10d946e0; position.w
//                 = DAT_10e5bc50 if decay kind 0 else 1/(range*range).
//                 Scales from 0x107179D0 (+0x8/+0xC, default) and 0x10717990
//                 (+0x10). Evidence: evidence/vertex_lights.txt,
//                 evidence/vertex_light_scales.txt.
//
// EXTERNAL CLAIMS (HYPOTHESES, not verified by the instructions above):
//   prototype_decomp (github.com/Arefaris/prototype_decomp) calls the runtime
//   values 1/2/3/4 "ambient/directional/point/spot", +0x108 "DecayRange::kind"
//   and user-data +0x18 "cheap". Prototype1-rtx (lights.rs / policy) reads
//   +0x158 and interprets several offsets as position/colour/intensity, plus
//   its own Spot-based filters. Those names and the resource schema are
//   interpretative only; the DLL bytes prove numbers, field transfers and
//   consumer branches, not the labels. We therefore use positional names.

#include <cstddef>
#include <cstdint>

namespace prototype_research {
namespace light_classification {

// Values actually written to +0x18C by the constructor. Positional names;
// see the HYPOTHESIS block above for the external enum labels.
enum class LightClass : std::uint32_t {
    one = 1,
    two = 2,
    three = 3,
    four = 4,
};

// HYPOTHESIS (external only): the label mapping used by prototype_decomp and
// Prototype1-rtx. Provided for readability; no instruction depends on it.
inline const char* hypothesized_type_name(LightClass type) {
    switch (type) {
    case LightClass::one:   return "ambient (external hypothesis)";
    case LightClass::two:   return "directional (external hypothesis)";
    case LightClass::three: return "point (external hypothesis)";
    case LightClass::four:  return "spot (external hypothesis)";
    }
    return "unknown";
}

struct Vec3 { float x, y, z; };
struct Vec4 { float x, y, z, w; };

// DLL-observed values; supplied by the caller, never hard-coded as ABI facts.
struct ClassificationGlobals {
    std::uint32_t ctor_default_colour = 0xFFFFFFFFu; // DAT_111bba24 (observed)
    float colour_scale = 1.0f / 255.0f;              // DAT_10d98924 (0x3B808081)
    float one = 1.0f;                                // DAT_10d946e0
    float half = 0.5f;                               // DAT_10d94cc4
    float small_decay = 0.0001f;                     // DAT_10da442c (0x38D1B717)
    float two_pi = 6.2831854820251465f;              // DAT_10e5e7a8 (0x40C90FDB)
    float neg_one = -1.0f;                           // DAT_10d94ff8
    float spot_outer = 1.0471975803375244f;          // DAT_10db8218 (~pi/3)
    float spot_inner = 0.2617993950843811f;          // DAT_10dc240c (~pi/12)
    float initial_position_w = 1.0000000116860974e-7f; // DAT_10e5bc50
};

// Observed offsets of the user-data object reached through Light+0x210.
// Names describe the observed reads; their semantic names are external
// hypotheses. Layout beyond these offsets is intentionally absent.
struct UserDataLayout {
    float intensity_mode1;  // +0x8, read by 0x107179D0 when mode == 1
    float intensity_mode0;  // +0xC, read by 0x107179D0 when mode == 0
    float range_scale;      // +0x10, read by 0x10717990
    std::int32_t cheap;     // +0x18, compared with 1 at 0x10718C60
};

// Only the observed part of the decay subobject at +0x108.
struct DecayKind {
    std::uint32_t kind; // +0, GetKind 0x10758B10; kind 0 gives the default range
};

// The fields of this chain that selection/lit upload actually read.
struct LightFields {
    bool enable_158 = false;                        // +0x158
    Vec4 colour_c8{0.0f, 0.0f, 0.0f, 0.0f};         // +0xC8..+0xD4 (w at +0xD4)
    LightClass type_18c = LightClass::one;          // +0x18C
    const UserDataLayout* user_data_210 = nullptr;  // +0x210 via GetUserData
    const DecayKind* decay_108 = nullptr;           // +0x108 via GetDecay
    Vec3 position_d8{0.0f, 0.0f, 0.0f};             // +0xD8 via GetPosition
    float cone_120 = 0.0f;                          // +0x120 (type tail / setter)
    float cone_124 = 0.0f;                          // +0x124 (type tail / setter)
    float colour_factor_128 = 0.0f;                 // +0x128, colour factor getter
};

// Content-stream framing and the subobject constructors are unresolved here:
// callers inject them and can observe the exact order of DLL calls.
struct LightContentStream {
    virtual ~LightContentStream() = default;
    virtual std::uint8_t read_length_byte() = 0;    // 0x10B9ACEC..F7
    virtual void skip(std::size_t byte_count) = 0;  // name bytes plus NUL
    virtual std::uint32_t read_u32() = 0;           // one 32-bit stream element
};

struct LightClassificationServices {
    virtual ~LightClassificationServices() = default;
    virtual void allocate(std::uint32_t bytes) = 0;            // 0x106E2930
    virtual void construct_base() = 0;                         // 0x1072D4B0
    virtual void construct_decay() = 0;                        // 0x10758AC0
    virtual void set_decay_mode(std::uint32_t mode) = 0;       // 0x10758B00
    virtual void finalize_decay() = 0;                         // 0x10758A40
    virtual void set_colour(Vec4 value) = 0;                   // 0x107582D0
    virtual void set_values_194(Vec3 value) = 0;               // 0x107584F0
    virtual void set_enable(bool value) = 0;                   // 0x107582B0
};

// Byte order observed in both readers: [16..23]=R, [8..15]=G, [0..7]=B,
// [24..31]=A; each byte is scaled by DAT_10d98924.
inline Vec4 unpack_colour(std::uint32_t packed, float scale) {
    return {static_cast<float>((packed >> 16) & 0xFFu) * scale,
            static_cast<float>((packed >> 8) & 0xFFu) * scale,
            static_cast<float>(packed & 0xFFu) * scale,
            static_cast<float>((packed >> 24) & 0xFFu) * scale};
}

// Loader mapping at 0x10B9AD68..0x10B9AD95 (three SUB/JZ tests, default 1).
inline LightClass map_stream_type(std::uint32_t raw) {
    if (raw == 1u) return LightClass::three;
    if (raw == 2u) return LightClass::two;
    if (raw == 3u) return LightClass::four;
    return LightClass::one;
}

// Result of the constructor's type-specific tail (0x1075B293/2A5/2D8/2E2).
struct TypedDefaults {
    float cone_120;
    float cone_124;
    float colour_factor_128;
    bool spot_early_return; // type 4 leaves through 0x1075B2A5..D5
};

// 0x1075AFB0, observable field defaults only. The type argument is stored
// unmodified at +0x18C; enable is on; user data is empty; the colour fourth
// component comes from the packed default. Subobject work is injected.
inline TypedDefaults apply_constructor_defaults(LightFields& fields,
                                                LightClass type,
                                                const ClassificationGlobals& g,
                                                LightClassificationServices& svc) {
    svc.construct_base();                              // 0x1072D4B0
    fields.enable_158 = true;                          // 0x1075B116
    fields.colour_c8 = unpack_colour(g.ctor_default_colour, g.colour_scale);
    fields.position_d8 = {0.0f, 0.0f, 0.0f};           // 0x1075B041..51
    fields.type_18c = type;                            // 0x1075B263
    fields.user_data_210 = nullptr;                    // 0x1075B26C
    fields.colour_factor_128 = 0.0f;                   // 0x1075B0CC
    svc.construct_decay();                             // 0x10758AC0

    if (type == LightClass::two) {
        fields.cone_120 = g.neg_one;                   // 0x1075B2E2
        fields.cone_124 = 0.0f;                        // 0x1075B2F3
    } else if (type == LightClass::three) {
        fields.cone_120 = g.two_pi;                    // 0x1075B2D8
        fields.cone_124 = 0.0f;
    } else if (type == LightClass::four) {
        fields.cone_120 = g.spot_outer;                // 0x1075B2A5
        fields.cone_124 = g.spot_inner;                // 0x1075B2BD
    } else {
        fields.cone_120 = g.two_pi;                    // 0x1075B293
        fields.cone_124 = 0.0f;
        fields.colour_factor_128 = g.one;              // 0x1075B29B: +0x128 = 1.0
    }
    // Both paths call 0x10758B00(0) then 0x10758A40 once.
    svc.set_decay_mode(0u);
    svc.finalize_decay();
    return {fields.cone_120, fields.cone_124, fields.colour_factor_128,
            type == LightClass::four};
}

struct LoadedHeader {
    std::uint32_t raw_type_word;
    LightClass mapped_type;
    TypedDefaults ctor_tail;
};

// Observed head of 0x10B9ACD0: name, unused word, type word, mapping,
// allocation + constructor, then the colour/values/enable overrides. The
// absolute type-word offset in the resource is not established (variable name
// length plus one preceding word), so the stream interface supplies it.
inline LoadedHeader load_classification_header(LightContentStream& stream,
                                               const ClassificationGlobals& g,
                                               LightFields& fields,
                                               LightClassificationServices& svc) {
    const std::uint8_t name_length = stream.read_length_byte();
    stream.skip(static_cast<std::size_t>(name_length) + 1u); // name bytes + NUL
    (void)stream.read_u32(); // preceding word; unused in the observed logic
    const std::uint32_t raw_type = stream.read_u32();
    const LightClass mapped = map_stream_type(raw_type);
    svc.allocate(0x228u);                              // 0x10B9AD95..ADB0
    const TypedDefaults tail = apply_constructor_defaults(fields, mapped, g, svc);

    const Vec4 streamed = unpack_colour(stream.read_u32(), g.colour_scale);
    svc.set_colour(streamed);                          // 0x107582D0
    fields.colour_c8 = streamed;
    const Vec3 values{static_cast<float>(stream.read_u32()),
                      static_cast<float>(stream.read_u32()),
                      static_cast<float>(stream.read_u32())};
    svc.set_values_194(values);                        // 0x107584F0
    const std::uint32_t enable_word = stream.read_u32();
    const bool enable = enable_word != 0u;             // CMP/CMP...SETNZ at 0x10B9AEC3
    svc.set_enable(enable);                            // 0x107582B0
    fields.enable_158 = enable;
    return {raw_type, mapped, tail};
}

// Selection routing. The +0x158 filter is applied in CollectLights before the
// +0x18C type split (evidence/light-158-instructions.txt, light-collection-
// asm.txt); a disabled light reaches none of the three lists.
struct SelectionRouting {
    bool first_active;
    bool point_pass;
    bool vertex;
};

inline bool has_unlimited_decay(const LightFields& f) {
    return f.decay_108 != nullptr && f.decay_108->kind == 0;
}

inline bool first_active_branch(const LightFields& f) {
    // 0x10718B85: type 4 always; 0x10718BA3..C4: type 1 or 2 with decay kind 0.
    return f.type_18c == LightClass::four ||
           (has_unlimited_decay(f) &&
            (f.type_18c == LightClass::one || f.type_18c == LightClass::two));
}

inline bool point_branch(const LightFields& f) {
    return f.type_18c == LightClass::three; // 0x10718BF8
}

inline bool vertex_branch(const LightFields& f) {
    // 0x10718C35 type 3; 0x10718C4E GetUserData; 0x10718C60 [data+0x18] == 1.
    return f.type_18c == LightClass::three &&
           (f.user_data_210 == nullptr || f.user_data_210->cheap == 1);
}

inline SelectionRouting classify_for_selection(const LightFields& f) {
    if (!f.enable_158) return {};
    return {first_active_branch(f), point_branch(f), vertex_branch(f)};
}

// Intensity/colour interpretation (0x107179D0, 0x10717990, 0x10717C60).
// The user-data object itself is injected; only the observed offsets exist.
inline float intensity_scale(const UserDataLayout* data, int scale_mode,
                             float default_scale) {
    if (data == nullptr) return default_scale;
    if (scale_mode == 0) return data->intensity_mode0;
    if (scale_mode == 1) return data->intensity_mode1;
    return default_scale;
}

inline float range_scale(const UserDataLayout* data, float default_scale) {
    return data == nullptr ? default_scale : data->range_scale;
}

inline float position_w(const DecayKind* decay, float range, float initial_w) {
    if (decay == nullptr || decay->kind == 0) return initial_w;
    return 1.0f / (range * range); // 0x10717C60 lines 116..124
}

// 0x10717C60 lines 125..155: each colour channel is multiplied by the fourth
// component at +0xD4 and by the intensity scale; the output w is DAT_10d946e0.
inline Vec4 lit_colour(const LightFields& f, int scale_mode,
                       float default_scale, float one) {
    const float scale = intensity_scale(f.user_data_210, scale_mode, default_scale);
    const float w = f.colour_c8.w;
    return {f.colour_c8.x * w * scale,
            f.colour_c8.y * w * scale,
            f.colour_c8.z * w * scale,
            one};
}

} // namespace light_classification
} // namespace prototype_research
