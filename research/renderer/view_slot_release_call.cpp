// Bounded model of the initial release call in prototypeenginef.dll D331.
// Evidence: evidence/view_slot_release_asm.txt, 0x10418166..0x10418176.
// This does not model the rest of FUN_10418160 or assert that its source
// object aliases the object used by FUN_1040DA90.
#include <cstdint>

namespace prototype_research {
namespace view_slot_release_call {

struct SourceObject {
    std::uint8_t padding[0x510]{};
    std::uint32_t slot_at_510 = 0xFFFFFFFFu;
};

using ReleaseFn = void (*)(void* receiver, std::uint32_t slot);

inline void release_initial_slot(SourceObject& source, void* global_receiver,
                                 ReleaseFn release) {
    const std::uint32_t slot = source.slot_at_510;
    release(global_receiver, slot);
}

} // namespace view_slot_release_call
} // namespace prototype_research
