// Bounded model of the pseudocode for FUN_1075A900 in
// evidence/light-state-functions.txt. This is not a runtime ABI reconstruction.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace prototype_research {

struct LightCtorGlobals {
    std::uint32_t vftable_word;
    std::uint32_t packed_colour;
    float colour_scale;
    std::uint32_t one_word;
    std::uint32_t default_48;
    std::uint32_t default_4b;
    std::uint32_t default_5b;
};

struct LightCtorServices {
    virtual ~LightCtorServices() = default;
    virtual void base_construct() = 0; // 0x1072D4B0
    virtual void construct_decay() = 0; // 0x10758AC0
    virtual void set_decay_field_zero() = 0; // 0x10758B00(0)
    virtual void finalize_decay() = 0; // 0x10758A40
};

// Limitation: callbacks do not receive this byte buffer, so any object writes
// performed inside opaque helpers are not reflected here. Stores are grouped
// for readable observation; this preserves final written values and helper
// ordering, but not every interleaving of individual stores around calls.
struct LightCtorObservation {
    std::array<std::uint8_t, 0x218> bytes{};
};

LightCtorObservation construct_default_light(const LightCtorGlobals& g,
                                              LightCtorServices& s,
                                              const LightCtorObservation& initial = {}) {
    LightCtorObservation o = initial;
    const auto put32 = [&](std::size_t offset, std::uint32_t value) {
        std::memcpy(o.bytes.data() + offset, &value, sizeof(value));
    };
    const auto put8 = [&](std::size_t offset, std::uint8_t value) { o.bytes[offset] = value; };
    const auto put16 = [&](std::size_t offset, std::uint16_t value) {
        std::memcpy(o.bytes.data() + offset, &value, sizeof(value));
    };
    s.base_construct();
    put32(0, g.vftable_word);
    for (std::size_t i : {0x10u,0x14u,0x18u}) put32(i, 0);
    // Float conversions are kept as bit patterns in this observation record.
    const auto float_bits = [](float f) {
        std::uint32_t bits;
        std::memcpy(&bits, &f, sizeof(bits));
        return bits;
    };
    put32(0xc8, float_bits(float((g.packed_colour >> 16) & 0xff) * g.colour_scale));
    put32(0xcc, float_bits(float((g.packed_colour >> 8) & 0xff) * g.colour_scale));
    put32(0xd0, float_bits(float(g.packed_colour & 0xff) * g.colour_scale));
    put32(0xd4, float_bits(float((g.packed_colour >> 24) & 0xff) * g.colour_scale));
    for (std::size_t i : {0xd8u,0xdcu,0xe0u,0xe4u,0xe8u,0xf0u,0xf8u,0x100u,0x104u}) put32(i, 0);
    put32(0xec,g.one_word); put32(0xf4,g.one_word); put32(0xfc,g.one_word);
    s.construct_decay();
    put32(0x120,g.default_48); put32(0x12c,g.default_4b);
    for (std::size_t i : {0x11cu,0x124u,0x128u,0x13cu,0x134u,0x138u}) put32(i,0);
    put8(0x130,1);
    for (std::size_t i : {0x140u,0x144u,0x150u,0x154u}) put32(i,0);
    put32(0x148,g.one_word); put32(0x14c,g.one_word);
    put8(0x158,1); put8(0x160,0); put32(0x164,0x400);
    put32(0x168,0); put32(0x16c,g.default_5b); put8(0x170,0);
    put32(0x174,0xffffffffu); put32(0x178,0);
    put32(0x180,g.one_word); put32(0x184,g.one_word); put32(0x18c,3);
    put8(0x190,1); put32(0x194,g.one_word); put32(0x198,0); put32(0x19c,0);
    for (std::size_t i=0x1a0; i<=0x208; i+=4) put32(i,0);
    put32(0x20c,0xffffffffu); put32(0x210,0); put16(0x214,0xffff);
    put8(0x216,0); put32(0x15c,0);
    s.set_decay_field_zero();
    s.finalize_decay();
    return o;
}
}
