#include "../view_slot_release_call.cpp"

#include <cassert>

using namespace prototype_research::view_slot_release_call;

namespace {
struct Capture {
    void* expected_receiver = nullptr;
    std::uint32_t expected_slot = 0;
    int calls = 0;
};
Capture capture;

void fake_release(void* receiver, std::uint32_t slot) {
    assert(receiver == capture.expected_receiver);
    assert(slot == capture.expected_slot);
    ++capture.calls;
}
}

int main() {
    SourceObject source{};
    int independent_global_receiver = 0;
    source.slot_at_510 = 5;
    capture = {&independent_global_receiver, 5, 0};

    release_initial_slot(source, &independent_global_receiver, fake_release);

    assert(capture.calls == 1);
    assert(source.slot_at_510 == 5); // this bounded caller does not clear it
}
