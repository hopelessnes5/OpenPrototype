// Behavioral model of FUN_10715B70, prototypeenginef.dll D331.
// Direct evidence: evidence/func_10715b70_asm.txt and _decompile.txt.
// Observed order: if new is non-null call virtual slot 0 on new; if old
// (the pointer currently stored at destination) is non-null call virtual slot
// 1 on old; then store new. No same-pointer guard is observed. Slot meanings
// and object type are intentionally unspecified. Research model only.
#include <cstdint>

namespace prototype_research {
struct VirtualObject {
    virtual void slot0() = 0;
    virtual void slot1() = 0;
};

void replace_opaque_pointer(VirtualObject*& destination,
                            VirtualObject* replacement) {
    if (replacement != nullptr) replacement->slot0();
    if (destination != nullptr) destination->slot1();
    destination = replacement;
}
} // namespace prototype_research
