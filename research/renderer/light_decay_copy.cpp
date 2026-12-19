// Bounded behavioral model of FUN_1075A7A0, prototypeenginef.dll D331.
// "Decay" is a project naming hypothesis; evidence only shows five copied
// 32-bit words and a helper call.
// Direct evidence: evidence/light-field-methods.txt, pseudocode for 0x1075A7A0:
// copy source words [0..3], clear destination word [4], call 0x10715B70
// with (&destination[4], source[4]), then return destination.
// The helper's behavior is deliberately opaque; no ownership/refcount claim.
// This high-level value model requires distinct source and target storage,
// matching the observed separate source and destination storage.
// Research only; not an ABI layout or runtime implementation.
#include <array>
#include <cstddef>
#include <cstdint>

namespace prototype_research {
struct DecayCopySource {
    std::array<std::uint32_t, 4> words;
    std::uintptr_t opaque;
};

struct DecayCopyTarget {
    std::array<std::uint32_t, 4> words{};
    std::uintptr_t opaque = 0;
};

using OpaqueCopyHelper = void (*)(std::uintptr_t* destination,
                                  std::uintptr_t source);

DecayCopyTarget& copy_decay_fields(DecayCopyTarget& destination,
                                   const DecayCopySource& source,
                                   OpaqueCopyHelper helper) {
    // The source is read as the destination words are written. As with the
    // original constructor, these must be distinct, non-overlapping objects.
    for (std::size_t i = 0; i < source.words.size(); ++i) {
        destination.words[i] = source.words[i];
    }

    destination.opaque = 0;
    helper(&destination.opaque, source.opaque);
    return destination;
}
} // namespace prototype_research
