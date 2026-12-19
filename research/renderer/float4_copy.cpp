// Readable model of the observed leaf at 0x1061DB20 in prototypeenginef.dll
// D331. This is a four-float copy only; it is not assigned a viewport meaning.
#include <array>

namespace prototype_research {

struct Float4CopyTarget {
    std::array<float, 4> words;
};

// [OBS] Four scalar arguments are stored in order at ECX + {0,4,8,0xC}.
void copy_four_floats(Float4CopyTarget& target,
                      float first, float second, float third, float fourth) {
    target.words[0] = first;
    target.words[1] = second;
    target.words[2] = third;
    target.words[3] = fourth;
}

} // namespace prototype_research
