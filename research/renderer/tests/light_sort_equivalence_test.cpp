// The reconstructed small-range branch must produce the same finite ordering
// as the standard library call identified in 0x10718B30. This does not model
// NaN handling or the exact x86 COMISS behaviour.
#include "../light_collection.cpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <random>
#include <vector>

using namespace prototype_research;

int main() {
    Light dummy{3, 1, {0, 0, 0}, 1};
    std::mt19937 random(0x10718A00u);
    std::uniform_real_distribution<float> distance(-1000.0f, 1000.0f);

    for (std::size_t count = 0; count <= 32; ++count) {
        for (int trial = 0; trial < 50; ++trial) {
            std::vector<DistanceEntry> reconstructed;
            std::vector<DistanceEntry> standard;
            for (std::size_t i = 0; i < count; ++i) {
                const float key = distance(random);
                reconstructed.push_back({&dummy, key});
                standard.push_back({&dummy, key});
            }
            sort_small_finite_distance_entries(reconstructed);
            std::sort(standard.begin(), standard.end(),
                      [](const DistanceEntry& a, const DistanceEntry& b) {
                          return a.distance < b.distance;
                      });
            assert(reconstructed.size() == standard.size());
            for (std::size_t i = 0; i < count; ++i) {
                assert(reconstructed[i].distance == standard[i].distance);
            }
        }
    }
    return 0;
}
