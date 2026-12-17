// Readable behavioural reconstruction of the first coherent part of 0x107A7400,
// the shader-constant upload for one light in prototypeenginef.dll D331.
// Image base 0x10000000. Research model only: not the original source, not an
// ABI overlay and not code for injection into the game. This is a scoped
// conversion: the spot-specific tail of the function is not reconstructed and
// is represented by a service call.
//
// Evidence: research/renderer/evidence/shader_constant_upload.txt and
// shader_constant_upload_asm.txt, extracted from our Ghidra project. The
// instructions confirm the factor getter 0x10758760 (+0x128), the two colour
// constant indices 0x11280FEC/0x11281094, the dirty bit 0x10 at +0x14C, and
// the zero branch writing {0,0,0,1}. The reciprocal attenuation and the type
// flags follow the decompiled body; their constant indices come from it as
// well and are supplied by services here.
#include "light_selection.cpp"

#include <cstddef>
#include <cstdint>

namespace prototype_research {

// Indices into the pddi float4 constant table. The numeric values live in
// globals and were not read from our DLL, so they are service parameters.
struct ShaderSlotIndices {
    std::uint32_t colour_a = 0;  // DAT_11280FEC
    std::uint32_t colour_b = 0;  // DAT_11281094
    std::uint32_t position = 0;  // DAT_11280AB4
    std::uint32_t direction = 0; // DAT_11281124
    std::uint32_t attenuation = 0; // DAT_11280CAC
    std::uint32_t type_flags = 0;  // DAT_11280A44
};

struct ShaderUploadGlobals {
    float one = 1.0f; // DAT_10D946E0
};

struct ShaderUploadServices {
    virtual ~ShaderUploadServices() = default;
    virtual float colour_factor(const Light& light) = 0;      // 0x10758760
    virtual Vec3 light_position(const Light& light) = 0;      // 0x10758340
    virtual Vec3 light_direction(const Light& light) = 0;     // 0x10758380
    virtual Vec4 light_colour(const Light& light) = 0;        // 0x10758300
    virtual Vec3 attenuation_values(const Light& light) = 0;  // 0x10758520
    virtual void mark_dirty(std::uint32_t bit) = 0;           // +0x14C
    virtual void write_constant(std::uint32_t index, const Vec4& value) = 0;
    virtual void finish_spot_path(const Light& light) = 0;    // not modelled
};

float safe_reciprocal(float value, float one) {
    return value == 0.0f ? 0.0f : one / value;
}

Vec4 scaled_colour(const Vec4& colour, float factor, float one) {
    return {colour.x * factor, colour.y * factor, colour.z * factor, one};
}

// 0x107A7400 (scoped). The colour is split between two shader constants by
// the factor at +0x128; the remaining constants carry position, direction,
// inverse attenuation and one-hot flags for light types 2/3/4.
void upload_shader_light_constants(const Light& light,
                                   const ShaderSlotIndices& indices,
                                   const ShaderUploadGlobals& globals,
                                   ShaderUploadServices& services) {
    const float factor = services.colour_factor(light);
    const Vec4 colour = services.light_colour(light);

    services.mark_dirty(0x10);
    if (factor <= 0.0f) {
        services.write_constant(indices.colour_a, {0.0f, 0.0f, 0.0f, globals.one});
        services.write_constant(indices.colour_b, colour);
    } else {
        services.write_constant(indices.colour_a, scaled_colour(colour, factor, globals.one));
        services.write_constant(indices.colour_b,
                                scaled_colour(colour, globals.one - factor, globals.one));
    }

    services.finish_spot_path(light); // 0x107A6B10 and the spot tail

    const Vec3 position = services.light_position(light);
    services.mark_dirty(0x8);
    services.write_constant(indices.position, {position.x, position.y, position.z, 0.0f});

    const Vec3 direction = services.light_direction(light);
    services.mark_dirty(0x8);
    services.write_constant(indices.direction, {direction.x, direction.y, direction.z, 0.0f});

    const Vec3 attenuation = services.attenuation_values(light);
    services.mark_dirty(0x8);
    services.write_constant(indices.attenuation,
                            {safe_reciprocal(attenuation.x, globals.one),
                             safe_reciprocal(attenuation.y, globals.one),
                             safe_reciprocal(attenuation.z, globals.one), 0.0f});

    const bool directional = light.type == LightType::directional;
    const bool point = light.type == LightType::point;
    const bool spot = light.type == LightType::spot;
    services.mark_dirty(0x10);
    services.write_constant(indices.type_flags,
                            {directional ? globals.one : 0.0f,
                             directional ? 0.0f : globals.one,
                             point ? globals.one : 0.0f,
                             spot ? globals.one : 0.0f});
}

} // namespace prototype_research
