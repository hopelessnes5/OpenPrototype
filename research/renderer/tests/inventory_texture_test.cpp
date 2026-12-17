#include "../inventory_texture.cpp"

#include <cassert>
#include <string>
#include <vector>

using namespace prototype_research;

struct RecordingInventory : InventoryServices {
    std::vector<std::string> calls;
    std::uint32_t current_clock = 100;
    bool available = true;
    std::uint32_t next_value = 7;

    bool stream_available() override { calls.push_back("available"); return available; }
    std::uint32_t clock() override { calls.push_back("clock"); return current_clock; }
    void consume(std::uint32_t amount) override {
        calls.push_back("consume:" + std::to_string(amount));
    }
    std::uint32_t read_plain(std::uint32_t count, std::uint32_t size) override {
        calls.push_back("plain:" + std::to_string(count) + "," + std::to_string(size));
        return next_value++;
    }
    std::uint32_t read_packed(std::uint32_t count, std::uint32_t size) override {
        calls.push_back("packed:" + std::to_string(count) + "," + std::to_string(size));
        return next_value++;
    }
    std::uint32_t intern_string(const std::string& text, std::uint32_t flag) override {
        calls.push_back("intern:" + text + ":" + std::to_string(flag));
        return 0x42;
    }
    void* cast_texture(std::uint32_t handle, std::uint32_t flag) override {
        calls.push_back("cast:" + std::to_string(handle) + ":" + std::to_string(flag));
        return reinterpret_cast<void*>(static_cast<std::uintptr_t>(handle));
    }
};

int main() {
    RecordingInventory services;

    // The plain/packed switch is the byte at +0x12.
    InventoryState plain;
    assert(read_value(plain, services, 1, 4) == 7);
    plain.packed = true;
    assert(read_value(plain, services, 3, 4) == 8);
    services.available = false;
    assert(read_value(plain, services, 1, 4) == 0);
    services.available = true;

    // has_next compares the clock with the tag+end of frame (index + 8).
    InventoryState state;
    state.frames.resize(12);
    state.frames[8].begin = 1;
    state.frames[8].end = 10;
    state.frames[8].stream_tag = 95;
    services.current_clock = 100;
    assert(inventory_has_next(state, services));
    state.frames[8].begin = state.frames[8].end;
    assert(!inventory_has_next(state, services));

    // advance increments +0x280 and consumes when the clock is behind the
    // frame's end; it then reads three values through the selected path.
    state.read_index = 0;
    state.frames[1].begin = 1;
    state.frames[1].end = 2;
    state.frames[1].value_74 = 120;
    state.frames[1].value_7c = 5;
    state.packed = false;
    services.calls.clear();
    inventory_advance(state, services);
    assert(state.read_index == 1);
    assert(services.calls[0] == "clock");
    assert(services.calls[1] == "consume:25");
    assert(services.calls[2] == "available");
    assert(state.frames[1].value_84 == 9);
    assert(state.frames[1].value_88 == 10);
    assert(state.frames[2].stream_tag == 11);

    // read_tag uses frame (index + 8), the secondary path uses +0x84 - 0xC.
    state.frames[9].stream_tag = 0x13001;
    state.frames[1].value_84 = 0x13002;
    assert(inventory_read_tag(state) == 0x13001);
    assert(inventory_read_tag_secondary(state) == 0x13002 - 0xC);

    // end decrements the separate +0x284 counter and consumes the sum of
    // +0x88 and +0x8C minus the clock.
    state.end_index = 1;
    state.frames[1].value_88 = 30;
    state.frames[1].value_8c = 40;
    services.calls.clear();
    inventory_end(state, services);
    assert(state.end_index == 0);
    assert(services.calls[0] == "clock");
    assert(services.calls[1] == "consume:" + std::to_string(70u - 100u));

    // Texture loading terminates the string, interns it and casts with the
    // supplied flag.
    services.calls.clear();
    void* result = load_inventory_texture("texture", services, 1);
    assert(result == reinterpret_cast<void*>(0x42));
    assert(services.calls[0].find("intern:texture") == 0); // includes terminating NUL
    assert(services.calls[1] == "cast:66:1");

    return 0;
}
