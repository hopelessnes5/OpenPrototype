// Readable behavioural reconstruction of pure3d::Light::Light / FUN_1075AFB0
// (prototypeenginef.dll D331, image base 0x10000000). Research model only:
// not the original source, not an ABI/layout declaration, and not for
// injection into the game.
//
// Evidence (our project):
//   research/renderer/evidence/light_ctor_rea.txt (REA 7.2.0 bundle,
//     analyze_function 0x1075afb0, evidence ev_eb3bde2af4ac2dc8ccc582f6d2910668a64999b18adbc6550c4ca98910a90a20)
//   research/renderer/evidence/light-state-functions.txt (FUN_1075afb0)
//   research/renderer/evidence/light-field-methods.txt / light-getters-asm.txt
// Cross-check: raw instructions in the REA bundle (assembly facet) and
// read-only globals read from F:\Prototype\prototypeenginef.dll.
//
// The constructor is __thiscall(this, light_type). It delegates base-object
// construction to FUN_1072d4b0 and decay-member construction to FUN_10758ac0
// (ECX = this+0x108); both are injected here because their internals are not
// modeled. The tail calls FUN_10758b00(0) and FUN_10758a40() (injected).
//
// Globals below are caller-supplied. Their DLL-observed D331 values are noted
// in comments; they were read from the DLL for confirmation, not assumed as
// ABI constants.
#include "light_selection.cpp"

#include <array>
#include <cstdint>

namespace prototype_research {

struct LightConstructorGlobals {
    std::uint32_t packed_default_colour = 0xFFFFFFFFu; // DAT_111bba24 (DLL-observed)
    float colour_scale = 1.0f / 255.0f;                // DAT_10d98924 (0x3b808081)
    float one = 1.0f;                                   // DAT_10d946e0
    float half = 0.5f;                                  // DAT_10d94cc4
    float small_decay = 0.0001f;                        // DAT_10da442c (0x38d1b717)
    float two_pi = 6.2831854820251465f;                 // DAT_10e5e7a8 (0x40c90fdb)
    float neg_one = -1.0f;                              // DAT_10d94ff8
    float spot_outer = 1.0471975803375244f;             // DAT_10db8218 (pi/3)
    float spot_inner = 0.2617993950843811f;             // DAT_10dc240c (pi/12)
};

struct LightConstructorState {
    // +0x00: vtable = pure3d::Light::vftable (0x10e5e8a8 in D331), set by ctor.
    std::uint32_t vtable = 0;

    std::uint32_t raw_10 = 0; // +0x10
    std::uint32_t raw_14 = 0; // +0x14
    std::uint32_t raw_18 = 0; // +0x18

    std::array<float, 4> color_c8{};   // +0xC8..+0xD4 (RGBA floats)
    std::array<float, 3> vector_d8{};  // +0xD8..+0xE0
    std::array<float, 3> vector_e4{};  // +0xE4..+0xEC
    float raw_f0 = 0.0f;  // +0xF0
    float raw_f4 = 0.0f;  // +0xF4
    float raw_f8 = 0.0f;  // +0xF8
    float raw_fc = 0.0f;  // +0xFC
    float raw_100 = 0.0f; // +0x100
    float raw_104 = 0.0f; // +0x104

    // +0x108: DecayRange member constructed by FUN_10758ac0(this+0x108).
    bool decay_constructed = false;

    float raw_11c = 0.0f;   // +0x11C
    float value_120 = 0.0f; // +0x120 (cone angle; also set by type tail)
    float value_124 = 0.0f; // +0x124 (cone angle; also set by type tail)
    float raw_128 = 0.0f;   // +0x128 (set to 0, then 1.0 for default type)
    float value_12c = 0.0f; // +0x12C (DAT_10d94cc4, 0.5f)
    std::uint32_t raw_134 = 0; // +0x134
    std::uint32_t raw_138 = 0; // +0x138
    float raw_13c = 0.0f; // +0x13C
    float raw_140 = 0.0f; // +0x140
    float raw_144 = 0.0f; // +0x144
    float raw_148 = 0.0f; // +0x148
    float raw_14c = 0.0f; // +0x14C
    std::uint32_t raw_150 = 0; // +0x150
    std::uint32_t raw_154 = 0; // +0x154
    std::uint8_t flag_158 = 0; // +0x158
    std::uint32_t raw_15c = 0; // +0x15C
    std::uint8_t raw_160 = 0; // +0x160
    std::uint32_t raw_164 = 0; // +0x164
    float raw_168 = 0.0f;      // +0x168
    float raw_16c = 0.0f;      // +0x16C (DAT_10da442c)
    std::uint8_t raw_170 = 0;  // +0x170
    std::uint32_t flags_174 = 0; // +0x174
    std::uint32_t raw_178 = 0; // +0x178
    float raw_180 = 0.0f; // +0x180
    float raw_184 = 0.0f; // +0x184
    std::uint32_t type_18c = 0; // +0x18C (LightType)
    std::uint8_t raw_190 = 0;   // +0x190
    std::array<float, 30> values_194_208{}; // +0x194..+0x208 (30 floats; first is 1.0)
    std::uint32_t raw_20c = 0;    // +0x20C
    std::uint32_t user_data_210 = 0; // +0x210
    std::uint16_t raw_214 = 0;    // +0x214
    std::uint8_t raw_216 = 0;     // +0x216
};

struct LightConstructorServices {
    virtual ~LightConstructorServices() = default;
    virtual void construct_base(LightConstructorState& self) = 0;
    virtual void construct_decay(LightConstructorState& self) = 0; // FUN_10758ac0 on this+0x108
    virtual void set_decay_mode(LightConstructorState& self, std::uint32_t mode) = 0; // FUN_10758b00
    virtual void finalize_decay(LightConstructorState& self) = 0; // FUN_10758a40
};

inline float unpack_colour_component(std::uint32_t packed, unsigned shift, float scale) {
    return static_cast<float>((packed >> shift) & 0xffu) * scale;
}

// 0x1075AFB0. Observable field-initialization behaviour only.
inline void apply_light_constructor(LightConstructorState& self,
                                    std::uint32_t light_type,
                                    const LightConstructorGlobals& g,
                                    LightConstructorServices& services) {
    services.construct_base(self);
    // vtable assignment (address literal in D331, verified in test).
    self.vtable = 0x10E5E8A8u;

    self.raw_10 = 0;
    self.raw_14 = 0;
    self.raw_18 = 0;

    // +0xC8..+0xD4: packed RGBA bytes scaled by DAT_10d98924.
    // Order by byte address: [26]=R, [25]=G, [24]=B, [27]=A.
    self.color_c8[0] = unpack_colour_component(g.packed_default_colour, 16, g.colour_scale);
    self.color_c8[1] = unpack_colour_component(g.packed_default_colour, 8, g.colour_scale);
    self.color_c8[2] = unpack_colour_component(g.packed_default_colour, 0, g.colour_scale);
    self.color_c8[3] = unpack_colour_component(g.packed_default_colour, 24, g.colour_scale);

    self.vector_d8 = {0.0f, 0.0f, 0.0f}; // +0xD8
    self.vector_e4 = {0.0f, 0.0f, g.one}; // +0xE4 (+0xEC = 1.0)
    self.raw_f0 = 0.0f;
    self.raw_f4 = g.one;
    self.raw_f8 = 0.0f;
    self.raw_fc = g.one;
    self.raw_100 = 0.0f;
    self.raw_104 = 0.0f;

    services.construct_decay(self); // FUN_10758ac0, ECX=this+0x108
    self.decay_constructed = true;

    self.value_12c = g.half; // +0x12C = DAT_10d94cc4
    self.raw_11c = 0.0f;
    self.raw_128 = 0.0f;
    self.raw_13c = 0.0f;
    self.raw_134 = 0;
    self.raw_138 = 0;
    self.raw_140 = 0.0f;
    self.raw_144 = 0.0f;
    self.raw_148 = g.one;
    self.raw_14c = g.one;
    self.raw_150 = 0;
    self.raw_154 = 0;
    self.flag_158 = 1;
    self.raw_160 = 0;
    self.raw_164 = 0x400u; // 1024
    self.raw_168 = 0.0f;
    self.raw_16c = g.small_decay; // +0x16C = DAT_10da442c
    self.raw_170 = 0;
    self.raw_178 = 0;
    self.raw_180 = g.one;
    self.raw_184 = g.one;
    self.raw_190 = 1;
    self.flags_174 = 0xFFFFFFFFu;
    self.values_194_208.fill(0.0f);
    self.values_194_208[0] = g.one; // +0x194 = 1.0
    self.raw_20c = 0xFFFFFFFFu;
    self.type_18c = light_type; // +0x18C
    self.user_data_210 = 0;
    self.raw_214 = 0xFFFFu;
    self.raw_216 = 0;
    self.raw_15c = 0;

    // Type-specific tail (assembly-confirmed):
    //   type==2: 0x120=-1.0 (DAT_10d94ff8), 0x124=0
    //   type==3: 0x120=2*pi (DAT_10e5e7a8), 0x124=0
    //   type==4: 0x120=pi/3 (DAT_10db8218), 0x124=pi/12 (DAT_10dc240c), own call path
    //   default: 0x120=2*pi (DAT_10e5e7a8), 0x124=0, and 0x128=1.0
    if (light_type == 2u) {
        self.value_120 = g.neg_one;
        self.value_124 = 0.0f;
    } else if (light_type == 3u) {
        self.value_120 = g.two_pi;
        self.value_124 = 0.0f;
    } else if (light_type == 4u) {
        self.value_120 = g.spot_outer;
        self.value_124 = g.spot_inner;
        services.set_decay_mode(self, 0); // FUN_10758b00(0)
        services.finalize_decay(self);    // FUN_10758a40()
        return;
    } else {
        self.value_120 = g.two_pi;
        self.raw_128 = g.one; // default only
        self.value_124 = 0.0f;
    }

    services.set_decay_mode(self, 0); // FUN_10758b00(0)
    services.finalize_decay(self);    // FUN_10758a40()
}

} // namespace prototype_research
