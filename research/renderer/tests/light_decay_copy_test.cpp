#include "../light_decay_copy.cpp"
#include <cassert>
using namespace prototype_research;
namespace {
std::uintptr_t* seen_target;
std::uintptr_t seen_source;
int calls;
DecayCopyTarget* expected_target;
const DecayCopySource* expected_source;
void helper(std::uintptr_t* target, std::uintptr_t source) {
 assert(target == &expected_target->opaque);
 assert(*target == 0);
 assert(expected_target->words == expected_source->words);
 assert(source == expected_source->opaque);
 ++calls;
 seen_target=target;
 seen_source=source;
 *target=source ^ 0x55u;
}
}
int main() {
 DecayCopySource source{{0x11,0x22,0x33,0x44},0x1234}; DecayCopyTarget target{{9,8,7,6},0xdead};
 expected_target=&target; expected_source=&source;
 auto& result=copy_decay_fields(target,source,helper);
 assert(&result==&target); assert((target.words==source.words));
 assert(calls==1 && seen_target==&target.opaque && seen_source==source.opaque);
 assert(target.opaque==(source.opaque ^ 0x55u));
}
