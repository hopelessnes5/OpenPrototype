// Readable behavioural reconstruction of 0x1076B040, the per-light pddi
// constant upload called by 0x10766470. prototypeenginef.dll D331, image
// base 0x10000000. Research model only: not the original source, not an ABI
// overlay and not code for injection into the game.
//
// Evidence: research/renderer/evidence/pddi_light_upload.txt and
// pddi_light_upload_asm.txt, extracted from our Ghidra project. Instructions
// confirm the four slot arrays at 0x111376AC / 0x11137694 / 0x1113767C /
// 0x111376C4 indexed by the hardware slot, the 0x14C dirty-bit OR, and the
// colour products red/alpha, green/alpha, blue/alpha. The cone coefficients
// come from the already reconstructed 0x10758D10 (spot_cone.cpp).
#include "spot_cone.cpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace prototype_research {

enum class ConstantGroup { colour, direction, position, range };

// Only the fields read by 0x1076B040. Declaration order is semantic; the
// comments carry the offsets established in earlier models.
struct PddiLight {
    Light light;
    Vec3 direction{0, 0, 0};  // +0xE4 through GetDirection
    ConeCoefficients cone;
};

struct PddiUploadGlobals {
    float default_range_a = 1.0f; // DAT_10DFC384; static value not read
    float default_range_b = 1.0f; // DAT_10DE9F24; static value not read
    float plane_offset = -0.0f;   // DAT_10D94664
};

struct PddiUploadServices {
    virtual ~PddiUploadServices() = default;
    virtual float intensity_scale(const Light& light, int mode) = 0;
    virtual float range_scale(const Light& light) = 0;
    virtual float second_colour_factor(const Light& light) = 0; // 0x10758760
    virtual bool is_enabled(const Light& light) = 0;            // 0x10758560
    virtual void write_constant(ConstantGroup group, unsigned slot, const Vec4& value) = 0;
    virtual void mark_dirty() = 0;
    virtual void setup_shadow(const Light& light) = 0;    // 0x10754810 / 0x107A7400
    virtual void finish_shadow(unsigned slot) = 0;        // 0x1076B020 / 0x107A8E20
};

// 0x1076B040. The original writes four float4 constants per light. The
// mode argument is the scale mode forwarded from the batch at 0x10766470.
void upload_pddi_light(const PddiLight& source, unsigned slot, int scale_mode,
                       const PddiUploadGlobals& globals,
                       PddiUploadServices& services) {
    const Light& light = source.light;
    const float scale = services.intensity_scale(light, scale_mode);
    const float range_scale = services.range_scale(light);
    const Vec4& colour = light.color;

    const Vec4 colour_constant{colour.x * colour.w * scale,
                               colour.y * colour.w * scale,
                               colour.z * colour.w * scale,
                               services.second_colour_factor(light)};
    const Vec4 direction_constant{globals.plane_offset - source.direction.x,
                                  globals.plane_offset - source.direction.y,
                                  globals.plane_offset - source.direction.z,
                                  source.cone.complement_21c};

    Vec4 range_constant{globals.default_range_a, globals.default_range_b,
                        0.0f, range_scale};
    if (!has_unlimited_decay(light)) {
        range_constant.x = source.cone.range_factor_220;
        range_constant.y = source.cone.second_range_factor_224;
    }

    const Vec4 position_constant{light.position.x, light.position.y, light.position.z,
                                 source.cone.numerator_218};

    services.mark_dirty();
    services.write_constant(ConstantGroup::colour, slot, colour_constant);
    services.mark_dirty();
    services.write_constant(ConstantGroup::direction, slot, direction_constant);
    services.mark_dirty();
    services.write_constant(ConstantGroup::position, slot, position_constant);
    services.mark_dirty();
    services.write_constant(ConstantGroup::range, slot, range_constant);

    if (!services.is_enabled(light)) return;
    services.setup_shadow(light);
    services.finish_shadow(slot);
}

} // namespace prototype_research
