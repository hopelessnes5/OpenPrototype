#include "../shader_matrix_build.cpp"

#include <cassert>
#include <cmath>

using namespace prototype_research;

int main() {
    Vec3SlotHolder holder;
    set_matrix_vector(holder, {1.0f, 2.0f, 3.0f});
    assert(holder.value.x == 1.0f && holder.value.y == 2.0f && holder.value.z == 3.0f);

    MatrixSlots matrix;
    init_spot_matrix(matrix, 7.0f, 8.0f, 9.0f);
    assert(matrix.values[0] == 7.0f && matrix.values[5] == 8.0f && matrix.values[10] == 9.0f);
    for (std::size_t i : {1u, 2u, 4u, 6u, 8u, 9u}) assert(matrix.values[i] == 0.0f);
    assert(!matrix.written[3] && !matrix.written[7] && !matrix.written[11]);

    RotationGlobals globals;
    MatrixSlots rotation;
    const float angle = 0.75f;
    build_rotation_matrix(rotation, std::sin(angle), std::cos(angle), globals);
    assert(rotation.values[0] == std::cos(angle));
    assert(rotation.values[1] == std::sin(angle));
    assert(rotation.values[4] == -std::sin(angle));
    assert(rotation.values[5] == std::cos(angle));
    assert(rotation.values[10] == 1.0f);
    assert(!rotation.written[3]);

    MatrixSlots diagonal;
    build_diagonal_matrix(diagonal, 5.0f);
    assert(diagonal.values[0] == 5.0f && diagonal.values[5] == 5.0f &&
           diagonal.values[10] == 5.0f);
    assert(diagonal.values[4] == 0.0f && diagonal.values[9] == 0.0f);

    return 0;
}
