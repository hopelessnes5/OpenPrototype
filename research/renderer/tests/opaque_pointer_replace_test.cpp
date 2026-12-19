#include <cassert>
#include <vector>
#include "../opaque_pointer_replace.cpp"
using namespace prototype_research;
struct Recorder final : VirtualObject {
 int id; std::vector<int>* events;
 Recorder(int i,std::vector<int>& e):id(i),events(&e){}
 void slot0() override { events->push_back(id*10); }
 void slot1() override { events->push_back(id*10+1); }
};
int main(){
 std::vector<int> e; Recorder old_obj(1,e),new_obj(2,e); VirtualObject* slot=&old_obj;
 replace_opaque_pointer(slot,&new_obj); assert(slot==&new_obj && (e==std::vector<int>{20,11}));
 e.clear(); slot=&old_obj; replace_opaque_pointer(slot,nullptr); assert(slot==nullptr && (e==std::vector<int>{11}));
 e.clear(); slot=nullptr; replace_opaque_pointer(slot,&new_obj); assert(slot==&new_obj && (e==std::vector<int>{20}));
 e.clear(); slot=nullptr; replace_opaque_pointer(slot,nullptr); assert(slot==nullptr && e.empty());
 e.clear(); slot=&old_obj; replace_opaque_pointer(slot,&old_obj); assert(slot==&old_obj && (e==std::vector<int>{10,11}));
}

