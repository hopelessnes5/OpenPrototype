# Default light constructor model (`0x1075A900`)

`light_default_ctor.cpp` is a bounded model of the pseudocode for `FUN_1075A900` in [light-state-functions.txt](evidence/light-state-functions.txt). The evidence identifies the target address and pseudocode body `0x1075A900–0x1075AC07`. The available [light_ctor_asm.txt](evidence/light_ctor_asm.txt) covers the related constructor at `0x1075AFB0`, not this target; direct instruction-level confirmation of `0x1075A900` is absent from the checked-in evidence.

The model records the pseudocode's observed field writes, including packed-color channel conversion, constant/default words, byte and halfword stores, and the final values around offsets `+0x158` and `+0x216`. Names and meanings assigned to fields remain hypotheses; the model does not claim a runtime object ABI. Global-derived values are supplied as inputs rather than asserted defaults.

Calls to `0x1072D4B0`, `0x10758AC0`, `0x10758B00(0)`, and `0x10758A40` are represented by callbacks. The callbacks do not receive the modeled byte buffer, so any helper side effects on the object are omitted. The model groups stores around the callbacks: it captures the pseudocode's call sequence and final directly modeled writes, but not every possible instruction-level interleaving or helper mutation.

`tests/light_default_ctor_test.cpp` checks selected word/byte values, preservation of adjacent sentinel bytes for partial-width stores, and callback order. It does not validate every byte against machine instructions, global initialization, helper internals, or runtime behavior.
