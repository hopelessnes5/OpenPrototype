#include "../visibility_frustum.cpp"

#include <array>
#include <cassert>
#include <cstdint>

using namespace prototype_research;

int main() {
    VisibilityGlobals globals; // size factor 12, plane offset 0
    std::array<Bounds, 4> boxes{
        Bounds{-1, -1, -1, 1, 1, 1},    // diagonal^2 == 12
        Bounds{-10, -10, -10, 10, 10, 10},
        Bounds{2, 2, 2, 1, 1, 1},       // invalid, min > max
        Bounds{0, 0, 0, 0.1f, 0.1f, 0.1f}, // below the minimum size
    };

    VisibilityTask task;
    task.bounds = boxes.data();
    task.object_count = 4;
    task.minimum_size = 1.0f;
    task.input_mask = {0xFu};
    cull_visibility(task, globals);

    assert(task.output_mask.size() == 1);
    assert(task.output_mask[0] == 0x3u); // only the two large valid boxes

    // A plane rejects the box whose chosen corner lies outside it.
    FrustumPlane plane{Vec3{0.0f, 0.0f, -1.0f}, 5.0f};
    task.planes = &plane;
    task.plane_count = 1;
    cull_visibility(task, globals);
    assert(task.output_mask[0] == 0x2u);

    // Cleared input bits survive into a cleared output word.
    task.input_mask = {0};
    task.plane_count = 0;
    cull_visibility(task, globals);
    assert(task.output_mask[0] == 0);

    // 33 objects need two 32-bit words; the second word's first bit is object 32.
    std::array<Bounds, 33> many;
    for (Bounds& box : many) box = Bounds{-5, -5, -5, 5, 5, 5};
    VisibilityTask larger;
    larger.bounds = many.data();
    larger.object_count = 33;
    larger.minimum_size = 1.0f;
    larger.input_mask = {0u, 1u};
    cull_visibility(larger, globals);
    assert(larger.output_mask.size() == 2);
    assert(larger.output_mask[0] == 0 && larger.output_mask[1] == 1u);

    // A degenerate box is smaller than any positive minimum size.
    Bounds degenerate{0, 0, 0, 0, 0, 0};
    VisibilityTask tiny;
    tiny.bounds = &degenerate;
    tiny.object_count = 1;
    tiny.minimum_size = 2.0f;
    tiny.input_mask = {1u};
    cull_visibility(tiny, globals);
    assert(tiny.output_mask[0] == 0);

    return 0;
}
