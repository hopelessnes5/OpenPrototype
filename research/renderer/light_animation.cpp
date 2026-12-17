// Readable behavioural reconstruction of 0x107B2FD0, the light animation
// controller's property update in prototypeenginef.dll D331. Image base
// 0x10000000. Research model only: not the original source, not an ABI
// overlay and not code for injection into the game.
//
// Evidence: research/renderer/evidence/light_animation.txt and
// research/renderer/evidence/light_animation_asm.txt, freshly extracted from
// our Ghidra project on 17 December 2026. The instructions confirm the
// controller's light at +0x114, the six label-pair tests at 0x106E7910, the
// packed colour shifts (>>16, >>8, &0xFF, >>24) scaled by DAT_10D98924, and
// the two cone setters 0x107583C0/0x10758410 taking consecutive floats.
// The helper labels are kept as their raw immediates: their names are an
// external hypothesis. Numeric values of the three globals are not claimed.
#include "light_fields.cpp"
#include "light_selection.cpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace prototype_research {

// The four label pairs tested by 0x106E7910, in dispatch order.
struct AnimationLabels {
    std::uint32_t parm = 0x4D524150;
    std::uint32_t vect = 0x54434556;
    std::uint32_t clear = 0x524C43;
    std::uint32_t rigid = 0x524944;
    std::uint32_t atten = 0x4E545441;
    std::uint32_t cone = 0x454E4F43;
    std::uint32_t label = 0x4C424145;
    std::uint32_t boolean = 0x4C4F4F42;
};

struct AnimationGlobals {
    float one = 1.0f;            // DAT_10D946E0
    float teleport_threshold = 0.0f; // DAT_10DA3660
    float color_scale = 1.0f;    // DAT_10D98924
};

struct AnimationController {
    LightFieldState* light = nullptr; // +0x114
};

// Unmapped engine helpers are injected so a test can observe the dispatch.
struct AnimationServices {
    virtual ~AnimationServices() = default;
    virtual float animation_time() = 0;
    virtual void begin_frame() = 0;
    virtual bool has_label(std::uint32_t first, std::uint32_t second) = 0;
    virtual Vec3 current_vector() = 0;
    virtual Vec3 vector_at(float time) = 0;
    virtual std::uint32_t decode_color(float time, float* floored) = 0;
    virtual void prepare_direction(float time) = 0;
    virtual Vec3 direction_vector(float time) = 0;
    virtual std::uint8_t decode_enable(float time, float* floored) = 0;
    virtual void set_colour(Vec4 colour) = 0;
    virtual void set_position(Vec3 position) = 0;
    virtual void set_direction(Vec3 direction) = 0;
    virtual void set_values_194(Vec3 values) = 0;
    virtual void set_cone_angle_120(float value) = 0;
    virtual void set_cone_angle_124(float value) = 0;
    virtual void set_enable_byte(std::uint8_t value) = 0;
};

// 0x107B2FD0. Each label pair independently decides which light field is
// updated; several may apply in the same frame. A large frame-to-frame jump
// in the animated position snaps the time back to its floor value.
void update_light_animation(AnimationController& controller,
                            const AnimationGlobals& globals,
                            const AnimationLabels& labels,
                            AnimationServices& services) {
    float time = services.animation_time();
    services.begin_frame();
    if (controller.light == nullptr) return;

    const float floored = std::floor(time);
    if (services.has_label(labels.parm, labels.vect)) {
        const Vec3 now = services.current_vector();
        const Vec3 next = services.vector_at(time + globals.one);
        const float dx = next.x - now.x;
        const float dy = next.y - now.y;
        const float dz = next.z - now.z;
        if (globals.teleport_threshold < std::sqrt(dx * dx + dy * dy + dz * dz)) {
            time = floored;
        }
    }

    if (services.has_label(labels.clear, labels.clear)) {
        float ignored = 0.0f;
        const std::uint32_t packed = services.decode_color(time, &ignored);
        const Vec4 colour{
            static_cast<float>((packed >> 16) & 0xFFu) * globals.color_scale,
            static_cast<float>((packed >> 8) & 0xFFu) * globals.color_scale,
            static_cast<float>(packed & 0xFFu) * globals.color_scale,
            static_cast<float>(packed >> 24) * globals.color_scale,
        };
        services.set_colour(colour);
    }

    if (services.has_label(labels.parm, labels.vect)) {
        services.set_position(services.current_vector());
    }
    if (services.has_label(labels.rigid, labels.vect)) {
        services.prepare_direction(time);
        services.set_direction(services.direction_vector(time));
    }
    if (services.has_label(labels.atten, labels.vect)) {
        services.set_values_194(services.direction_vector(time));
    }
    if (services.has_label(labels.cone, labels.vect)) {
        const Vec3 angles = services.direction_vector(time);
        services.set_cone_angle_120(angles.x);
        services.set_cone_angle_124(angles.y);
    }
    if (services.has_label(labels.label, labels.boolean)) {
        float ignored = 0.0f;
        services.set_enable_byte(services.decode_enable(time, &ignored));
    }
}

} // namespace prototype_research
