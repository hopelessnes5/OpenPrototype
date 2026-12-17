// Readable behavioural reconstruction of the inventory/texture helpers used
// by 0x10B9ACD0 in prototypeenginef.dll D331. Image base 0x10000000.
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game. Scope: the helper calls that drive the
// property loop and load a named texture; the surrounding loader is modelled
// separately in light_loader.cpp.
//
// Evidence: research/renderer/evidence/inventory_helpers.txt and
// inventory_helpers_asm.txt, extracted from our Ghidra project on 17 Dec 2026.
// Instructions confirm the 0x10-byte frame stride, the counter at +0x280
// used by advance/read_tag and the different counter at +0x284 used by
// end_property (the decompiler reports only +0x280), fields +0x84/+0x88/
// +0x8C, the byte at +0x12 selecting the two read paths, and the second
// return path of read_tag that reads +0x84 and subtracts 0xC.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace prototype_research {

struct InventoryFrame {
    std::uint32_t begin = 0;           // frame +0x00
    std::uint32_t end = 0;             // frame +0x04 (relative to stream)
    std::uint32_t stream_tag = 0;      // (index + 8) * 0x10
    std::uint32_t value_74 = 0;
    std::uint32_t value_7c = 0;
    std::uint32_t value_84 = 0;
    std::uint32_t value_88 = 0;
    std::uint32_t value_8c = 0;
};

struct InventoryState {
    bool packed = false;               // byte at +0x12
    std::uint32_t read_index = 0;       // +0x280
    std::uint32_t end_index = 0;        // +0x284
    std::vector<InventoryFrame> frames;
};

struct InventoryServices {
    virtual ~InventoryServices() = default;
    virtual bool stream_available() = 0;      // 0x1060B240
    virtual std::uint32_t clock() = 0;        // 0x1060A530
    virtual void consume(std::uint32_t amount) = 0; // 0x1060B2C0
    virtual std::uint32_t read_plain(std::uint32_t count, std::uint32_t size) = 0; // 0x1060AC20
    virtual std::uint32_t read_packed(std::uint32_t count, std::uint32_t size) = 0; // 0x1060B130
    virtual std::uint32_t intern_string(const std::string& text, std::uint32_t flag) = 0; // 0x1005D5E0
    virtual void* cast_texture(std::uint32_t handle, std::uint32_t flag) = 0; // vtable +0x14
};

// 0x1060B260. The byte at +0x12 chooses between the plain and packed read
// paths; when the stream is unavailable the read is a no-op.
std::uint32_t read_value(InventoryState& state, InventoryServices& services,
                         std::uint32_t count, std::uint32_t size) {
    if (!services.stream_available()) return 0;
    if (!state.packed) return services.read_plain(count, size);
    return services.read_packed(count, size);
}

// 0x1060B8A0. The frame is at (index + 8) * 0x10.
bool inventory_has_next(const InventoryState& state, InventoryServices& services) {
    const std::size_t frame_index = static_cast<std::size_t>(state.read_index) + 8;
    if (frame_index >= state.frames.size()) return false;
    const InventoryFrame& frame = state.frames[frame_index];
    if (frame.begin >= frame.end) return false;
    const std::uint32_t available = services.clock();
    return available < frame.stream_tag + frame.end;
}

// 0x1060B8E0. A bounded model of the stream consumption: the original calls
// 0x1060B2C0 with (value_7C + value_74) - clock when the clock is behind.
void inventory_advance(InventoryState& state, InventoryServices& services) {
    ++state.read_index;
    const std::size_t frame_index = static_cast<std::size_t>(state.read_index);
    if (frame_index >= state.frames.size()) return;
    const InventoryFrame& frame = state.frames[frame_index];
    const std::uint32_t until = frame.value_74 + frame.value_7c;
    const std::uint32_t now = services.clock();
    if (now < until) services.consume(until - now);
    state.frames[frame_index].stream_tag = now;
    state.frames[frame_index].value_84 = read_value(state, services, 1, 4);
    state.frames[frame_index].value_88 = read_value(state, services, 1, 4);
    // The next frame's tag field is written by the third read in the binary;
    // represented here as a separate field for clarity.
    state.frames[frame_index + 1 < state.frames.size() ? frame_index + 1 : frame_index].stream_tag =
        read_value(state, services, 1, 4);
}

// 0x1060BAE0: read the tag from (index + 8) * 0x10. The secondary return
// path in the instructions (+0x84 - 0xC) is exposed separately for tests.
std::uint32_t inventory_read_tag(const InventoryState& state) {
    const std::size_t frame_index = static_cast<std::size_t>(state.read_index) + 8;
    if (frame_index < state.frames.size()) return state.frames[frame_index].stream_tag;
    return 0;
}

std::uint32_t inventory_read_tag_secondary(const InventoryState& state) {
    const std::size_t frame_index = static_cast<std::size_t>(state.read_index);
    if (frame_index >= state.frames.size()) return 0;
    return state.frames[frame_index].value_84 - 0xC;
}

// 0x1060BA90. Note the different counter (+0x284) in the instructions.
void inventory_end(InventoryState& state, InventoryServices& services) {
    const std::size_t frame_index = static_cast<std::size_t>(state.end_index);
    if (frame_index < state.frames.size()) {
        const InventoryFrame& frame = state.frames[frame_index];
        services.consume(frame.value_88 + frame.value_8c - services.clock());
    }
    if (state.end_index != 0) --state.end_index;
}

// The texture sub-tags 0x1300E / 0x1300C / 0x13011 of 0x10B9ACD0: read a
// string, terminate it, intern it, then cast through the inventory's vtable
// slot +0x14. The vtable itself is opaque and injected as a service.
void* load_inventory_texture(const std::string& raw_name, InventoryServices& services,
                             std::uint32_t cast_flag) {
    std::string terminated = raw_name;
    terminated.push_back('\0');
    const std::uint32_t handle = services.intern_string(terminated, 1);
    return services.cast_texture(handle, cast_flag);
}

} // namespace prototype_research
