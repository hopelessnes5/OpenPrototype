// Bounded behavioral model of prototypeenginef.dll D331 FUN_107A8E20.
// Evidence: evidence/shader_constant_upload.txt (entry 0x107A8E20).
// The external prototype_decomp project identifies this as
// LightingInputs::SetSpotLight, but does not implement the method.
#include <cstdint>

namespace prototype_research {

struct ShadowState {
    std::uint32_t cached_light = 0; // x86 address stored at this +0x10
    std::uint8_t cached_flag = 0;    // this +0x14
};

struct ShadowStateServices {
    virtual ~ShadowStateServices() = default;
    virtual std::uint8_t is_enabled(std::uint32_t light) = 0; // 0x10758560, ECX=light
    virtual void unchanged_enabled_pair() = 0; // opaque call 0x107A6B90
    virtual std::uint8_t apply_spot_settings(std::uint32_t light, std::uint32_t flag) = 0; // 0x107A8A10
};

// Confirmed branches and writes only; helper internals remain opaque.
void set_spot_light(ShadowState& state, std::uint32_t light,
                    std::uint32_t flag, std::uint8_t force,
                    ShadowStateServices& services) {
    std::uint32_t value = 1;
    if (force == 1) {
        value = flag;
    } else {
        if (light == 0 || static_cast<std::uint8_t>(flag) != 1) return;
        if (services.is_enabled(light) != 1) return;
        if (light == state.cached_light && state.cached_flag == 1) {
            services.unchanged_enabled_pair();
            return;
        }
    }

    if (services.apply_spot_settings(light, value) == 0) {
        state.cached_flag = 0;
        state.cached_light = 0;
        return;
    }
    state.cached_light = light;
    state.cached_flag = static_cast<std::uint8_t>(value);
}

} // namespace prototype_research
