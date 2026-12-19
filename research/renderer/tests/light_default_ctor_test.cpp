#include "../light_default_ctor.cpp"
#include <cassert>
#include <cstring>
#include <vector>
using namespace prototype_research;
struct Services : LightCtorServices {
    std::vector<int> calls;
    void base_construct() override { calls.push_back(1); }
    void construct_decay() override { calls.push_back(2); }
    void set_decay_field_zero() override { calls.push_back(3); }
    void finalize_decay() override { calls.push_back(4); }
};
static std::uint32_t word(const LightCtorObservation& o, std::size_t offset) {
    std::uint32_t v; std::memcpy(&v, o.bytes.data()+offset, 4); return v;
}
int main() {
    LightCtorGlobals g{0x1234, 0x80402010, 0.5f, 0x3f800000, 11, 12, 13};
    LightCtorObservation initial; initial.bytes.fill(0xA5);
    Services s;
    auto o = construct_default_light(g, s, initial);
    assert((s.calls == std::vector<int>{1,2,3,4}));
    assert(word(o,0)==0x1234 && word(o,0xc8)==0x42000000); // 64 * 0.5 = 32
    assert(word(o,0xcc)==0x41800000 && word(o,0xd0)==0x41000000); // 16, 8
    assert(word(o,0xd4)==0x42800000); // 128 * 0.5 = 64
    assert(word(o,0xec)==g.one_word && word(o,0xf0)==0);
    assert(word(o,0xf4)==g.one_word && word(o,0xf8)==0 && word(o,0xfc)==g.one_word);
    assert(word(o,0xe8)==0 && word(o,0x120)==11 && word(o,0x12c)==12);
    assert(o.bytes[0x130]==1 && o.bytes[0x131]==0xA5 && o.bytes[0x132]==0xA5 && o.bytes[0x133]==0xA5);
    assert(o.bytes[0x158]==1 && o.bytes[0x159]==0xA5 && o.bytes[0x15a]==0xA5 && o.bytes[0x15b]==0xA5);
    assert(o.bytes[0x160]==0 && word(o,0x164)==0x400 && word(o,0x16c)==13);
    assert(o.bytes[0x170]==0 && word(o,0x174)==0xffffffffu);
    assert(word(o,0x18c)==3 && o.bytes[0x190]==1 && o.bytes[0x191]==0xA5);
    assert(word(o,0x1a0)==0 && word(o,0x208)==0);
    assert(word(o,0x20c)==0xffffffffu && word(o,0x210)==0);
    assert(o.bytes[0x214]==0xff && o.bytes[0x215]==0xff && o.bytes[0x216]==0);
    assert(o.bytes[0x217]==0xA5);
}
