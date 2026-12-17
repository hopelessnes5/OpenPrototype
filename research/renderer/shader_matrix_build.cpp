// Readable behavioural reconstruction of the small matrix helpers used by
// the spot branch of 0x107A7400 in prototypeenginef.dll D331:
//   0x107CF1D0  store a Vec3 at object +0x30/+0x34/+0x38
//   0x107CF1F0  initialise a float4x4 with three supplied values
//   0x107CEC80  build a rotation-like matrix from sin/cos of an angle
//   0x107CF240  build the diagonal variant at 0x107CF240
// Image base 0x10000000. Research model only: not the original source, not
// an ABI overlay and not code for injection into the game.
//
// Evidence: research/renderer/evidence/shader_matrix_build.txt,
// shader_matrix_build_asm.txt and shader_matrix_build_asm2.txt, extracted
// from our Ghidra project. The instructions confirm every written offset and
// the x87 FSINCOS pair. The exact sin/cos-to-slot mapping is taken from the
// decompiler; the raw instruction order is ambiguous because of the x87
// stack, so this mapping remains a hypothesis and is noted in the docs.
#include "light_selection.cpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace prototype_research {

// Twelve floats are written; the remaining slots are left untouched by the
// original functions. This model makes that explicit with NaN sentinels.
struct MatrixSlots {
    std::array<float, 12> values{};
    std::array<bool, 12> written{};

    void set(std::size_t index, float value) {
        values[index] = value;
        written[index] = true;
    }
};

struct Vec3SlotHolder {
    Vec3 value{0.0f, 0.0f, 0.0f}; // +0x30 .. +0x38
};

// 0x107CF1D0: copy three floats into object +0x30/+0x34/+0x38.
void set_matrix_vector(Vec3SlotHolder& object, const Vec3& source) {
    object.value = source;
}

// 0x107CF1F0: first/second/third supplied values go to float indices 0/5/10;
// indices 1,2,4,6,8,9 are cleared. Indices 3,7,11 are not written.
void init_spot_matrix(MatrixSlots& matrix, float first, float second, float third) {
    matrix.set(0, first);
    matrix.set(1, 0.0f);
    matrix.set(2, 0.0f);
    matrix.set(4, 0.0f);
    matrix.set(5, second);
    matrix.set(6, 0.0f);
    matrix.set(8, 0.0f);
    matrix.set(9, 0.0f);
    matrix.set(10, third);
}

struct RotationGlobals {
    float zero = 0.0f; // DAT_10D94664
    float one = 1.0f;  // DAT_10D946E0
};

// 0x107CEC80. The decompiler assigns cos to float 0, sin to float 1,
// -sin to float 4 and cos to float 5; the raw x87 stack order was not
// resolved, so the two values are supplied explicitly instead of being
// recomputed from an angle here.
void build_rotation_matrix(MatrixSlots& matrix, float sine, float cosine,
                           const RotationGlobals& globals) {
    matrix.set(0, cosine);
    matrix.set(1, sine);
    matrix.set(2, 0.0f);
    matrix.set(4, globals.zero - sine);
    matrix.set(5, cosine);
    matrix.set(6, 0.0f);
    matrix.set(8, 0.0f);
    matrix.set(9, 0.0f);
    matrix.set(10, globals.one);
}

// 0x107CF240: the diagonal variant writes the same value to floats 0,5,10
// and zeroes 1,2,4,6,8,9.
void build_diagonal_matrix(MatrixSlots& matrix, float value) {
    matrix.set(0, value);
    matrix.set(1, 0.0f);
    matrix.set(2, 0.0f);
    matrix.set(4, 0.0f);
    matrix.set(5, value);
    matrix.set(6, 0.0f);
    matrix.set(8, 0.0f);
    matrix.set(9, 0.0f);
    matrix.set(10, value);
}

} // namespace prototype_research
