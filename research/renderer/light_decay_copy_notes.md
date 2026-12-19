# Light decay copy notes: 0x1075A7A0

This is a bounded research model of FUN_1075A7A0 in prototypeenginef.dll D331.

## Evidence and model

The only direct evidence used is the pseudocode for 0x1075A7A0 in evidence/light-field-methods.txt. It shows four consecutive 32-bit words copied from source to destination, destination word 4 cleared, then a call to 0x10715B70(destination + 4, source + 4), returning the destination pointer. The helper is opaque in this model; no ownership or reference-count semantics are inferred.

See light_decay_copy.cpp. The value model assumes distinct, non-overlapping source and destination storage, as in construction into a separate object. Aliasing and overlapping storage are outside its modeled behavior.

## Test

tests/light_decay_copy_test.cpp checks the four word copies, that the callback observes a cleared destination slot, callback target and source arguments, one callback invocation, and the returned destination. The test is registered in tests/run_tests.cmd; the full runner passed.
