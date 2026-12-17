// Readable behavioural reconstruction of the property dispatch loop in
// 0x10B9ACD0 (content-inventory light loader), prototypeenginef.dll D331.
// Image base 0x10000000. Research model only: not the original source, not an
// ABI overlay and not code for injection into the game. This is a FIRST
// conversion: the surrounding inventory/texture machinery is injected behind
// an interface and is not reconstructed here.
//
// Evidence: research/renderer/evidence/light_loader.txt and
// research/renderer/evidence/light_loader_asm.txt, extracted from our Ghidra
// project on 17 December 2026. Instructions confirm the jump table
// `tag - 0x13001 <= 0x11` (0x13001..0x13012), the nested sub-tag tests
// (0x1300E/0x1300F, 0x13013, 0x1300C/0x1300D), and the setter calls at
// 0x10758350, 0x10758390, 0x10758310, 0x107583C0, 0x10758410, 0x10758EA0,
// 0x10758EF0, 0x10758AC0, 0x10758B00, 0x1075A830, 0x1075A7F0,
// 0x1075A810, 0x10758720 and 0x107587F0. Tag names are guesses; the raw
// tag values are used below. `push_back_sub_tag` is a modelling device: in
// the binary each nested loop has its own inventory scope, while the shared
// service queue here needs a tag returned to the caller after a break.
#include "light_selection.cpp"

#include <cstddef>
#include <cstdint>

namespace prototype_research {

// The property tags handled by the primary switch.
enum class LightPropertyTag : std::uint32_t {
    direction = 0x13001,
    position = 0x13002,
    cone = 0x13003,
    shadow = 0x13004,
    decay = 0x13006,
    unknown_09 = 0x13009,
    unknown_10 = 0x13010,
    unknown_11 = 0x13011,
    unknown_f0 = 0x13012,
};

enum class SubTag : std::uint32_t {
    end = 0,
    shadow_texture = 0x1300E,
    shadow_value = 0x1300F,
    shadow_params = 0x13013,
    decay_texture = 0x1300C,
    decay_value = 0x1300D,
};

struct LoaderGlobals {
    float color_scale = 1.0f;      // DAT_10D98924
    float default_shadow = 1.0f;   // DAT_10D94CC4
    std::uint32_t unknown_mask = 0; // DAT_1120A5C4
};

// Inventory reads and the opaque setters are injected. A test supplies a
// scripted inventory and observes which light fields were touched.
struct LightLoaderServices {
    virtual ~LightLoaderServices() = default;
    virtual bool has_next_property() = 0;
    virtual void advance_property() = 0;
    virtual std::uint32_t read_property_tag() = 0;
    virtual void end_property() = 0;
    virtual bool has_next_sub_property() = 0;
    virtual void advance_sub_property() = 0;
    virtual std::uint32_t read_sub_tag() = 0;
    virtual void push_back_sub_tag(std::uint32_t tag) = 0;
    virtual void end_sub_property() = 0;
    virtual std::uint32_t read_u32() = 0;
    virtual Vec3 read_vec3() = 0;
    virtual void* load_texture() = 0;
    virtual void set_colour(Vec4 value) = 0;
    virtual void set_values_194(Vec3 value) = 0;
    virtual void set_enable(bool value) = 0;
    virtual void set_direction(Vec3 value) = 0;
    virtual void set_position(Vec3 value) = 0;
    virtual void set_cone_120(float value) = 0;
    virtual void set_cone_124(float value) = 0;
    virtual void set_shadow(void* texture, float value) = 0;
    virtual void set_shadow_enabled(bool value) = 0;
    virtual void set_shadow_params(float a, float b, float c) = 0;
    virtual void configure_decay(bool enabled, float a, float b) = 0;
    virtual void set_decay_texture(void* texture, float value) = 0;
    virtual void set_unknown_09(bool value) = 0;
    virtual void set_unknown_10(float value) = 0;
    virtual void set_unknown_11(void* texture, Vec3 a, Vec3 b) = 0;
    virtual void set_unknown_f0(Vec3 value) = 0;
};

// The three scalar fields read before the loop, plus the loop itself.
void load_light_properties(const LoaderGlobals& globals, LightLoaderServices& services) {
    const std::uint32_t packed = services.read_u32();
    const Vec4 colour{
        static_cast<float>((packed >> 16) & 0xFFu) * globals.color_scale,
        static_cast<float>((packed >> 8) & 0xFFu) * globals.color_scale,
        static_cast<float>(packed & 0xFFu) * globals.color_scale,
        static_cast<float>(packed >> 24) * globals.color_scale,
    };
    services.set_colour(colour);
    const Vec3 values_194{static_cast<float>(services.read_u32()),
                           static_cast<float>(services.read_u32()),
                           static_cast<float>(services.read_u32())};
    services.set_values_194(values_194);
    services.set_enable(services.read_u32() != 0);

    while (services.has_next_property()) {
        services.advance_property();
        const std::uint32_t tag = services.read_property_tag();
        switch (tag) {
        case static_cast<std::uint32_t>(LightPropertyTag::direction):
            services.set_direction(services.read_vec3());
            break;
        case static_cast<std::uint32_t>(LightPropertyTag::position):
            services.set_position(services.read_vec3());
            break;
        case static_cast<std::uint32_t>(LightPropertyTag::cone): {
            services.set_cone_120(static_cast<float>(services.read_u32()));
            services.set_cone_124(static_cast<float>(services.read_u32()));
            void* texture = nullptr;
            float value = globals.default_shadow;
            while (services.has_next_sub_property()) {
                services.advance_sub_property();
                const std::uint32_t sub = services.read_sub_tag();
                if (sub != static_cast<std::uint32_t>(SubTag::shadow_texture) &&
                    sub != static_cast<std::uint32_t>(SubTag::shadow_value)) {
                    services.push_back_sub_tag(sub); // belongs to a later property
                    break;
                }
                if (sub == static_cast<std::uint32_t>(SubTag::shadow_texture)) {
                    texture = services.load_texture();
                } else {
                    value = static_cast<float>(services.read_u32());
                }
                services.end_sub_property();
            }
            services.set_shadow(texture, value);
            break;
        }
        case static_cast<std::uint32_t>(LightPropertyTag::shadow): {
            services.set_shadow_enabled(services.read_u32() == 1);
            while (services.has_next_sub_property()) {
                services.advance_sub_property();
                const std::uint32_t sub = services.read_sub_tag();
                if (sub != static_cast<std::uint32_t>(SubTag::shadow_params)) {
                    services.push_back_sub_tag(sub); // belongs to a later property
                    break;
                }
                const float a = static_cast<float>(services.read_u32());
                const float b = static_cast<float>(services.read_u32());
                const float c = static_cast<float>(services.read_u32());
                services.set_shadow_params(a, b, c);
                services.end_sub_property();
            }
            break;
        }
        case static_cast<std::uint32_t>(LightPropertyTag::decay): {
            const bool enabled = services.read_u32() == 1;
            const float a = static_cast<float>(services.read_u32());
            const float b = static_cast<float>(services.read_u32());
            services.configure_decay(enabled, a, b);
            void* texture = nullptr;
            float value = globals.default_shadow;
            while (services.has_next_sub_property()) {
                services.advance_sub_property();
                const std::uint32_t sub = services.read_sub_tag();
                if (sub != static_cast<std::uint32_t>(SubTag::decay_texture) &&
                    sub != static_cast<std::uint32_t>(SubTag::decay_value)) {
                    services.push_back_sub_tag(sub);
                    break;
                }
                if (sub == static_cast<std::uint32_t>(SubTag::decay_texture)) {
                    texture = services.load_texture();
                } else {
                    value = static_cast<float>(services.read_u32());
                }
                services.end_sub_property();
            }
            services.set_decay_texture(texture, value);
            break;
        }
        case static_cast<std::uint32_t>(LightPropertyTag::unknown_09):
            services.set_unknown_09((globals.unknown_mask & services.read_u32()) != 0);
            break;
        case static_cast<std::uint32_t>(LightPropertyTag::unknown_10):
            services.set_unknown_10(static_cast<float>(services.read_u32()));
            break;
        case static_cast<std::uint32_t>(LightPropertyTag::unknown_11): {
            const Vec3 first = services.read_vec3();
            const Vec3 second = services.read_vec3();
            services.set_unknown_11(services.load_texture(), first, second);
            break;
        }
        case static_cast<std::uint32_t>(LightPropertyTag::unknown_f0):
            services.set_unknown_f0(services.read_vec3());
            break;
        default:
            break; // tags outside 0x13001..0x13012 take the switch default
        }
        services.end_property();
    }
}

} // namespace prototype_research
