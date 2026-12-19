#include <array>
#include <cstddef>
#include <cstdint>

namespace prototype_research {

struct ViewTaskPacketSource {
    std::uint8_t byte_00 = 0;
    std::uint32_t dword_04 = 0;
    std::uint32_t dword_08 = 0;
    std::uint32_t dword_0c = 0;
    std::uint32_t dword_10 = 0;
    std::uint32_t dword_14 = 0;
};

struct ViewTaskPacketPrefix {
    std::array<std::uint32_t, 8> dwords{};
};

// Bounded prefix of 0x10B7F570; see evidence/view_task_packet_copy.txt.
// Models only zeroing and field copies, not the subsequent pointer writes,
// list handling or dispatch. The byte-slot observation assumes little-endian
// host representation; these semantic types are not a runtime ABI layout.
// The semantic input and output are distinct objects: overlapping memory,
// which the DLL zeroes before reading the source, is not represented.
inline void copy_view_task_packet_prefix(ViewTaskPacketPrefix& out,
                                         const ViewTaskPacketSource& src) {
    out.dwords.fill(0);
    auto* bytes = reinterpret_cast<std::uint8_t*>(out.dwords.data());
    bytes[2] = src.byte_00;
    out.dwords[1] = src.dword_08;
    out.dwords[2] = src.dword_04;
    out.dwords[4] = src.dword_0c;
    out.dwords[5] = src.dword_10;
    out.dwords[6] = src.dword_14;
}

} // namespace prototype_research
