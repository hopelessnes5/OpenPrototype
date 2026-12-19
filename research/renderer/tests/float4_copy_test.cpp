#include "../float4_copy.cpp"

#include <cassert>

int main() {
    prototype_research::Float4CopyTarget target{{{-1.0f, -1.0f, -1.0f, -1.0f}}};

    prototype_research::copy_four_floats(target, 1.25f, -2.5f, 3.75f, 4.5f);

    assert(target.words[0] == 1.25f);
    assert(target.words[1] == -2.5f);
    assert(target.words[2] == 3.75f);
    assert(target.words[3] == 4.5f);
}
