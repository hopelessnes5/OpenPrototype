#include <cstdint>

namespace prototype_research {

struct ViewTaskSetupFields {
    std::uintptr_t task_id = 0;
    std::uintptr_t lookup_result = 0;
    std::uintptr_t record = 0;
    std::uintptr_t buffer = 0;
    std::uintptr_t fourth_argument = 0;
};

// Models observed stores in 0x10B7F3E0; see evidence/view_task_setup_args.txt.
// The lookup is opaque and these fields are not an ABI layout. In particular,
// the caller's separate state write and other helper calls are not modeled.
template <typename Lookup>
bool configure_view_task(ViewTaskSetupFields& fields,
                         std::uintptr_t a1,
                         std::uintptr_t a2,
                         std::uintptr_t a3,
                         std::uintptr_t fourth_argument,
                         Lookup lookup) {
    if (a1 == 0) {
        return false;
    }

    const std::uintptr_t result = lookup(a1);
    // The DLL stores the lookup result before testing it, including zero.
    fields.lookup_result = result;
    if (result == 0) {
        return false;
    }

    fields.task_id = a1;
    fields.record = a2;
    fields.buffer = a3;
    fields.fourth_argument = fourth_argument;
    return true;
}

} // namespace prototype_research
