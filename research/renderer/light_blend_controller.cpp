// Readable behavioural reconstruction of 0x107B3320, the blending light
// animation controller in prototypeenginef.dll D331. Image base 0x10000000.
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game.
//
// Evidence: research/renderer/evidence/light_blend_controller.txt and
// light_blend_controller_asm.txt, extracted from our Ghidra project. The
// controller is the near-duplicate of 0x107B2FD0 with a different policy: it
// accumulates weighted samples into every light field, clamps the packed
// colour bytes to 0..255, and sets the enable byte from the accumulated
// value compared with DAT_10D94CC4. The instructions correct the pseudocode
// here: the final call to 0x107582B0 passes AL=0/1, not a word derived from
// the return of 0x107582D0. Helper labels are kept as raw values.
#include "light_selection.cpp"

#include <cstddef>
#include <cstdint>

namespace prototype_research {

struct BlendLabels {
    std::uint32_t clear = 0x524C43;
    std::uint32_t parm = 0x4D524150;
    std::uint32_t vect = 0x54434556;
    std::uint32_t rigid = 0x524944;
    std::uint32_t atten = 0x4E545441;
    std::uint32_t cone = 0x454E4F43;
    std::uint32_t label = 0x4C424145;
    std::uint32_t boolean = 0x4C4F4F42;
};

struct BlendGlobals {
    float color_scale = 1.0f;   // DAT_10D98924
    float enable_threshold = 0.0f; // DAT_10D94CC4
};

struct BlendController {
    const void* light = nullptr; // +0x114; null means no work
    std::uint32_t sample_count = 0; // +0x28
};

struct BlendServices {
    virtual ~BlendServices() = default;
    virtual void begin_sample() = 0;
    virtual float sample_time() = 0;
    virtual float blend_weight() = 0;
    virtual bool has_label(std::uint32_t first, std::uint32_t second) = 0;
    virtual std::uint32_t decode_color(float time) = 0;
    virtual Vec3 vector_at(float time) = 0;
    virtual std::uint8_t decode_enable(float time) = 0;
    virtual void set_position(Vec3 value) = 0;
    virtual void set_direction(Vec3 value) = 0;
    virtual void set_values_194(Vec3 value) = 0;
    virtual void set_cone_120(float value) = 0;
    virtual void set_cone_124(float value) = 0;
    virtual void set_colour(Vec4 value) = 0;
    virtual void set_enable(bool value) = 0;
};

std::uint32_t clamp_byte(float value) {
    if (value < 0.0f) return 0;
    if (value > 255.0f) return 255;
    return static_cast<std::uint32_t>(value);
}

Vec3 blend_vec3(Vec3 accumulated, const Vec3& sample, float weight, float complement) {
    return {sample.x * weight + accumulated.x * complement,
            sample.y * weight + accumulated.y * complement,
            sample.z * weight + accumulated.z * complement};
}

// 0x107B3320. Every sample contributes to the same accumulators with the
// weight returned by 0x10777580 and its complement. The final colour bytes
// are clamped and repacked before being sent to 0x107582D0.
void update_blended_light(const BlendController& controller,
                          const BlendGlobals& globals,
                          const BlendLabels& labels,
                          BlendServices& services) {
    if (controller.light == nullptr) return;

    Vec4 colour{0, 0, 0, 0};
    Vec3 position{0, 0, 0};
    Vec3 direction{0, 0, 0};
    Vec3 values_194{0, 0, 0};
    Vec3 cone{0, 0, 0};
    float enable = 0.0f;

    for (std::uint32_t sample = 0; sample < controller.sample_count; ++sample) {
        services.begin_sample();
        const float time = services.sample_time();
        const float weight = services.blend_weight();
        const float complement = 1.0f - weight;

        if (services.has_label(labels.clear, labels.clear)) {
            const std::uint32_t packed = services.decode_color(time);
            colour.x = static_cast<float>((packed >> 16) & 0xFFu) * weight + colour.x * complement;
            colour.y = static_cast<float>((packed >> 8) & 0xFFu) * weight + colour.y * complement;
            colour.z = static_cast<float>(packed & 0xFFu) * weight + colour.z * complement;
            colour.w = static_cast<float>(packed >> 24) * weight + colour.w * complement;
        }
        if (services.has_label(labels.parm, labels.vect)) {
            position = blend_vec3(position, services.vector_at(time), weight, complement);
        }
        if (services.has_label(labels.rigid, labels.vect)) {
            direction = blend_vec3(direction, services.vector_at(time), weight, complement);
        }
        if (services.has_label(labels.atten, labels.vect)) {
            values_194 = blend_vec3(values_194, services.vector_at(time), weight, complement);
        }
        if (services.has_label(labels.cone, labels.vect)) {
            cone = blend_vec3(cone, services.vector_at(time), weight, complement);
        }
        if (services.has_label(labels.label, labels.boolean)) {
            const float value = services.decode_enable(time) == 1 ? 1.0f : 0.0f;
            enable = value * weight + enable * complement;
        }
    }

    const std::uint32_t r = clamp_byte(colour.x);
    const std::uint32_t g = clamp_byte(colour.y);
    const std::uint32_t b = clamp_byte(colour.z);
    const std::uint32_t a = clamp_byte(colour.w);
    const std::uint32_t packed = ((a << 8 | r) << 8 | g) << 8 | b;

    services.set_position(position);
    services.set_direction(direction);
    services.set_values_194(values_194);
    services.set_cone_120(cone.x);
    services.set_cone_124(cone.y);
    const Vec4 final_colour{static_cast<float>((packed >> 16) & 0xFFu) * globals.color_scale,
                            static_cast<float>((packed >> 8) & 0xFFu) * globals.color_scale,
                            static_cast<float>(packed & 0xFFu) * globals.color_scale,
                            static_cast<float>(packed >> 24) * globals.color_scale};
    services.set_colour(final_colour);
    services.set_enable(enable > globals.enable_threshold);
}

} // namespace prototype_research
