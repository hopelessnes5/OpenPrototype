#include "../view_task_packet.cpp"

#include <cassert>
#include <cstdint>

using namespace prototype_research;

int main() {
    ViewTaskPacketPrefix packet;
    packet.dwords.fill(0xDEADBEEF);
    const ViewTaskPacketSource source{
        0xA7, 0x11223344, 0x55667788, 0, 0x99AABBCC, 0xDDEEFF01};

    copy_view_task_packet_prefix(packet, source);

    const auto* bytes = reinterpret_cast<const std::uint8_t*>(packet.dwords.data());
    assert(bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 0xA7 && bytes[3] == 0);
    assert(packet.dwords[0] == 0x00A70000); // little-endian byte slot +2
    assert(packet.dwords[1] == 0x55667788);
    assert(packet.dwords[2] == 0x11223344);
    assert(packet.dwords[3] == 0); // untouched after zero initialization
    assert(packet.dwords[4] == 0); // observed source +0x0C is zero
    assert(packet.dwords[5] == 0x99AABBCC);
    assert(packet.dwords[6] == 0xDDEEFF01);
    assert(packet.dwords[7] == 0); // untouched after zero initialization
}
