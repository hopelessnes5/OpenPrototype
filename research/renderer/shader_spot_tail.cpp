// Readable behavioural reconstruction of the spot branch of 0x107A7400 in
// prototypeenginef.dll D331. Image base 0x10000000. Research model only: not
// the original source, not an ABI overlay and not code for injection into the
// game. Scope: the cone-coefficient and angle constants and their cleared
// non-spot counterpart. The matrix-building tail (0x107CF1D0 etc.) is not
// reconstructed and is represented by a service call.
//
// Evidence: research/renderer/evidence/shader_constant_upload.txt (body) and
// shader_spot_tail_asm2.txt (instructions). The instructions confirm the
// type-4 test at +0x18C, the type flag constant 0x11280A44, the sin/cos pair
// and the calls to 0x10758380, 0x10758CD0 and 0x10758CF0. The coefficient
// arithmetic follows the decompiled body; its global values are supplied by
// the caller rather than asserted from the DLL.
#include "light_selection.cpp"

#include <cmath>
#include <cstdint>

namespace prototype_research {

struct SpotShaderGlobals {
    float angle_scale = 1.0f;        // DAT_10D94CC4
    float coefficient = 1.0f;        // DAT_10D94FF8
    float one = 1.0f;                // DAT_10D946E0
    float angle_offset = 0.0f;       // DAT_10E63CEC
    float zero_range = 0.0f;         // DAT_10E63D04
    float min_angle = 0.0f;          // DAT_10D9BFC8
};

struct SpotShaderConstants {
    float cone_a = 0.0f;    // +0x200
    float cone_b = 0.0f;    // +0x1FC
    float range = 0.0f;     // +0x1F8
    float cos2 = 0.0f;      // +0x1EC
    float angle_scaled = 0.0f; // +0x1DC
    float angle2 = 0.0f;    // +0x1D8
    float sin2 = 0.0f;      // +0x1D4
    float cos_angle2 = 0.0f; // +0x1D0
};

struct SpotShaderServices {
    virtual ~SpotShaderServices() = default;
    virtual float angle_120() = 0;      // 0x10758400
    virtual float derived_angle() = 0;  // 0x10758E50, computed from +0x120/+0x124
    virtual float cone_range() = 0;     // 0x10758470 / 0x10758480
    virtual bool has_shadow() = 0;      // 0x10758610
    virtual std::uint32_t shadow_word() = 0; // shadow +0x10
    virtual void mark_dirty(std::uint32_t bit) = 0;
    virtual void write_constant(std::uint32_t index, const Vec4& value) = 0;
    virtual void bind_shadow_texture(std::uint32_t word) = 0; // 0x1061A470
    virtual void set_shadow_flag(bool value) = 0;             // DAT_11280E24
    virtual void build_matrices() = 0;                        // not modelled
};

SpotShaderConstants compute_spot_constants(const SpotShaderGlobals& globals,
                                           SpotShaderServices& services) {
    SpotShaderConstants out;
    const float scaled = services.angle_120() * globals.angle_scale;
    const float cos_scaled = std::cos(scaled);
    out.angle2 = services.derived_angle() + scaled + globals.angle_offset;
    const float cos2 = std::cos(out.angle2);
    out.cos2 = cos2;
    out.cone_a = globals.coefficient / (cos2 - cos_scaled);
    out.cone_b = globals.one - out.cone_a * cos_scaled;
    out.range = services.cone_range();
    out.angle_scaled = scaled + globals.angle_offset;
    out.sin2 = std::sin(out.angle2);
    out.cos_angle2 = cos2;
    return out;
}

// 0x107A7400 spot branch. A non-spot light clears both constant groups and
// the shadow flag instead of computing the cone values.
void upload_spot_shader_constants(LightType type,
                                  std::uint32_t cone_index,
                                  std::uint32_t angle_index,
                                  const SpotShaderGlobals& globals,
                                  SpotShaderServices& services) {
    const bool spot = type == LightType::spot;
    SpotShaderConstants values;
    if (spot) {
        values = compute_spot_constants(globals, services);
        services.build_matrices();
    }

    services.mark_dirty(0x10);
    services.write_constant(cone_index, {values.cone_a, values.cone_b,
                                         values.range, values.cos2});
    services.write_constant(angle_index, {values.angle_scaled, values.angle2,
                                          values.sin2, values.cos_angle2});

    const std::uint32_t shadow = spot && services.has_shadow() ? services.shadow_word() : 0u;
    services.mark_dirty(0x1);
    services.bind_shadow_texture(shadow);
    services.mark_dirty(0x40);
    services.set_shadow_flag(spot && services.has_shadow());
}

} // namespace prototype_research
