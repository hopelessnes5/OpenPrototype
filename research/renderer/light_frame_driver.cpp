// Readable behavioural reconstruction of the per-frame light driver of
// prototypeenginef.dll D331:
//   0x1076E5C0  top-level light step (this = renderer context)
//   0x1076E5A0  conditional preparation via pass context +0xC
//   0x10754690  walk the context's linked list and update each node
//   0x10717920  returns the global LightSelection pointer
//   0x107545E0  flag test, called with an explicit zero argument
// Image base 0x10000000. Research model only: not the original source, not an
// ABI overlay and not code for injection into the game.
//
// Evidence extracted from our own Ghidra project on 13 December 2026:
//   research/renderer/evidence/light_frame_driver.txt     (pseudocode)
//   research/renderer/evidence/light_frame_driver_asm.txt (instruction check)
// The instructions confirm: 0x1076E5C0 calls the selection getter, then
// Fill, then the flag test with a pushed zero, then (conditionally) the
// preparation call, then the list walk. 0x1076E5A0 uses pass context +8,
// falling back to +4, and sends that pointer together with context +0xC.
// 0x10754690 walks context +0x18 with next at node +0x1C.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace prototype_research {

// Replaces the unknown engine services so that a test can observe the order
// of calls. The original callees are not modelled by this file.
struct LightFrameServices {
    virtual ~LightFrameServices() = default;
    virtual void* get_light_selection() = 0;
    virtual void fill_light_selection(void* selection, const void* pass_context) = 0;
    virtual bool should_prepare(const void* context) = 0;
    virtual void prepare_lights(const void* context, const void* chosen_view) = 0;
    virtual void update_light_node(void* node, const void* pass_context) = 0;
};

struct RendererNode {
    RendererNode* next = nullptr;
};

// Only the members read by the three functions. Declaration order is
// semantic; comments carry the observed offsets.
struct LightFrameContext {
    const void* at_4 = nullptr;             // +0x04
    const void* at_8 = nullptr;             // +0x08
    const void* at_c = nullptr;             // +0x0C
    std::uint32_t flags_20 = 0;             // +0x20
    RendererNode* node_head = nullptr;      // +0x18
};

const void* choose_view(const LightFrameContext& context) {
    // 0x1076E5A0: +8 first, +4 when +8 is null.
    return context.at_8 != nullptr ? context.at_8 : context.at_4;
}

// 0x1076E5C0. `context` is ECX, `pass_context` is the stack argument. The
// return value is the global selection pointer from 0x10717920; the original
// discards it on the stack but immediately uses it as ECX for Fill.
void* run_light_frame(LightFrameContext& context, const void* pass_context,
                      LightFrameServices& services) {
    void* selection = services.get_light_selection();
    services.fill_light_selection(selection, pass_context);

    if (services.should_prepare(&context)) {
        services.prepare_lights(&context, choose_view(context));
    }

    // 0x10754690: the original walks a null-terminated linked list. A
    // cycle guard exists in this model only, so malformed test input cannot
    // hang; the binary has no such guard.
    for (RendererNode* node = context.node_head; node != nullptr; node = node->next) {
        services.update_light_node(node, pass_context);
    }
    return selection;
}

// The observed instantaneous form of 0x107545E0: the caller pushes zero, so
// the function reduces to bit 0 of context +0x20. The recursive branch for a
// non-zero argument is not reachable from 0x1076E5C0.
bool flag_test_with_zero(const LightFrameContext& context) {
    return (context.flags_20 & 1u) != 0;
}

} // namespace prototype_research
