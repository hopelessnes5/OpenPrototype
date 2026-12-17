#include "../userdata_assignment.cpp"

#include <cassert>
#include <string>
#include <vector>

using namespace prototype_research;

struct CountingRef : RefCounted {
    std::string name;
    std::vector<std::string>* log;
    CountingRef(const char* n, std::vector<std::string>& l) : name(n), log(&l) {}
    void add_ref() override { log->push_back("add:" + name); }
    void release() override { log->push_back("release:" + name); }
};

int main() {
    std::vector<std::string> log;
    RefCounted* slot = nullptr;
    CountingRef first("first", log);
    CountingRef second("second", log);

    // Empty slot: only the new object is AddRef'd.
    assign_user_data(slot, &first);
    assert(slot == &first);
    assert((log == std::vector<std::string>{"add:first"}));

    // Replacement: AddRef(new) precedes Release(old).
    log.clear();
    assign_user_data(slot, &second);
    assert(slot == &second);
    assert((log == std::vector<std::string>{"add:second", "release:first"}));

    // Assigning the same object still performs both calls, in that order.
    log.clear();
    assign_user_data(slot, &second);
    assert(slot == &second);
    assert((log == std::vector<std::string>{"add:second", "release:second"}));

    // Null: no AddRef, old object is released, slot becomes null.
    log.clear();
    assign_user_data(slot, nullptr);
    assert(slot == nullptr);
    assert((log == std::vector<std::string>{"release:second"}));

    // Clear helpers release and null; clearing an empty slot is a no-op.
    assign_user_data(slot, &first);
    log.clear();
    clear_user_data(slot);
    assert(slot == nullptr);
    assert((log == std::vector<std::string>{"release:first"}));
    log.clear();
    clear_user_data(slot);
    assert(log.empty());

    return 0;
}
