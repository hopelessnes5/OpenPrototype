// Readable behavioural reconstruction of 0x10758BE0 (user-data assignment
// with reference counting) and of the nearby clear helpers at 0x10758C10 /
// 0x10758C30 in prototypeenginef.dll D331. Image base 0x10000000.
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game.
//
// Evidence: research/renderer/evidence/userdata_assignment.txt and
// userdata_assignment_asm.txt, extracted from our Ghidra project. The
// instructions confirm the order: AddRef on the new object (vtable slot 0,
// ECX = new), Release on the old object (vtable slot 4, ECX = old), then the
// pointer store. Null objects skip their call. The slot is Light+0x210 for
// GetUserData (0x107582A0), already established in light_selection.cpp.
#include <cstdint>

namespace prototype_research {

// Models the pure3d::RefCounted vtable calls. The original uses COM-style
// AddRef/Release; the names are inferred from the call order, not proven by
// the static bytes.
struct RefCounted {
    virtual ~RefCounted() = default;
    virtual void add_ref() = 0;   // vtable +0
    virtual void release() = 0;   // vtable +4
};

// 0x10758BE0. `slot` stands for the pointer at Light+0x210.
void assign_user_data(RefCounted*& slot, RefCounted* next) {
    if (next != nullptr) next->add_ref();
    if (slot != nullptr) slot->release();
    slot = next;
}

// 0x10758C10 / 0x10758C30: release the old object and clear the slot.
void clear_user_data(RefCounted*& slot) {
    if (slot == nullptr) return;
    slot->release();
    slot = nullptr;
}

} // namespace prototype_research
