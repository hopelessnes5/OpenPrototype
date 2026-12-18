// OpenPrototype SDK seed: resolved engine entry points (RVAs) for the
// functions that already have readable C++ models.
//
// This header declares the layout contract only. Resolving it against a real
// process image and installing MinHook detours remains future work (see
// docs/HOOK_PATTERNS.md); nothing in the SDK writes to a game process yet.
// Addresses in comments are D331 image-base addresses for reference; the
// struct stores RVAs resolved at runtime.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace openprototype {
namespace sdk {

// One resolved entry per modelled subsystem. `nullopt` means the signature
// was absent or ambiguous, so the corresponding hook must stay inactive.
struct EngineLayout {
    // 0x10754D50 render_main_view (camera_view.cpp)
    std::optional<std::size_t> main_view_rva;
    // 0x10718B30 LightSelection::Fill, via the collect_frame_lights pattern
    std::optional<std::size_t> collect_frame_lights_rva;
    // 0x107283A0 visibility::RunTest (visibility_frustum.cpp)
    std::optional<std::size_t> visibility_worker_rva;
    // 0x1076E5C0 per-frame light driver (light_frame_driver.cpp)
    std::optional<std::size_t> light_frame_driver_rva;
};

// The two D331/18E4 reference builds used by Prototype1-rtx. Matching a hash
// is a useful diagnostic but is not required by the scanner: signatures use
// ?? wildcards for relocations and call displacements.
inline constexpr const char* kEngineSha256D331 =
    "D331BE205BDDE99897952EE88261AB7E63C5C65E36A4660E2A367886A3537071";
inline constexpr const char* kEngineSha25618E4 =
    "18E4219525509CCB2E5F0D81D4BCA2CC41C113F9D261CC6DCC8937CE2E56A84B";

} // namespace sdk
} // namespace openprototype
