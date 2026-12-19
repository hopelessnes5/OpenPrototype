#include "../view_task_setup.cpp"

#include <cassert>

using namespace prototype_research;

int main() {
    ViewTaskSetupFields fields{0x22, 0x33, 0x44, 0x55, 0x66};
    unsigned lookup_calls = 0;
    auto successful_lookup = [&](std::uintptr_t id) {
        ++lookup_calls;
        assert(id == 0xA1);
        return std::uintptr_t{0xB1};
    };

    assert(configure_view_task(fields, 0xA1, 0xA2, 0xA3, 0xA4,
                               successful_lookup));
    assert(lookup_calls == 1);
    assert(fields.task_id == 0xA1);
    assert(fields.lookup_result == 0xB1);
    assert(fields.record == 0xA2);
    assert(fields.buffer == 0xA3);
    assert(fields.fourth_argument == 0xA4);

    fields = {0x22, 0x33, 0x44, 0x55, 0x66};
    lookup_calls = 0;
    assert(!configure_view_task(fields, 0, 0xA2, 0xA3, 0xA4,
                                [&](std::uintptr_t) {
                                    ++lookup_calls;
                                    return std::uintptr_t{0xB1};
                                }));
    assert(lookup_calls == 0);
    assert(fields.task_id == 0x22);
    assert(fields.lookup_result == 0x33 && fields.record == 0x44);
    assert(fields.buffer == 0x55 && fields.fourth_argument == 0x66);

    assert(!configure_view_task(fields, 0xA1, 0xA2, 0xA3, 0xA4,
                                [&](std::uintptr_t id) {
                                    ++lookup_calls;
                                    assert(id == 0xA1);
                                    return std::uintptr_t{0};
                                }));
    assert(lookup_calls == 1);
    assert(fields.task_id == 0x22);
    assert(fields.lookup_result == 0 && fields.record == 0x44);
    assert(fields.buffer == 0x55 && fields.fourth_argument == 0x66);
}
