#include "../vertex_lights.cpp"

#include <array>
#include <cassert>
#include <cstddef>

using namespace prototype_research;

int main() {
    DecayRange bounded_decay{1, 0.0f, 2.0f};
    DecayRange unbounded_decay{0, 0.0f, 10000.0f};
    ProtoLightUserData data{2.0f, 3.0f, 1.5f, 1}; // mode 1 = +0x8, mode 0 = +0xC

    Light bounded{LightType::point, true, &bounded_decay, {1, 2, 3}, &data,
                  {0.5f, 0.25f, 0.125f, 4.0f}};
    Light unbounded{LightType::point, true, &unbounded_decay, {4, 5, 6}, nullptr,
                    {1.0f, 1.0f, 1.0f, 2.0f}};

    UploadGlobals globals;
    globals.initial_position_w = 0.0000001f;
    globals.global_one = 1.0f;

    LightList vertex;
    vertex.entries = {&bounded, &unbounded};
    ConstantBank bank;
    upload_vertex_lights(vertex, true, bank, globals);

    assert(bank.flags == 0x10);
    assert(bank.values[position_0].x == 1.0f && bank.values[position_0].y == 2.0f);
    assert(bank.values[position_0].z == 3.0f && bank.values[position_0].w == 0.25f);
    assert(bank.values[color_0].x == 6.0f && bank.values[color_0].y == 3.0f);
    assert(bank.values[color_0].z == 1.5f && bank.values[color_0].w == 1.0f);

    assert(bank.values[position_1].x == 4.0f && bank.values[position_1].y == 5.0f);
    assert(bank.values[position_1].z == 6.0f && bank.values[position_1].w == 0.0000001f);
    assert(bank.values[color_1].x == 2.0f && bank.values[color_1].w == 1.0f);
    for (int index : {position_2, color_2, position_3, color_3, position_4, color_4}) {
        assert(bank.values[index].x == 0.0f && bank.values[index].y == 0.0f);
        assert(bank.values[index].z == 0.0f && bank.values[index].w == 0.0f);
    }

    // With mode 0 the selection is ignored: all five slots are cleared.
    ConstantBank cleared;
    upload_vertex_lights(vertex, false, cleared, globals);
    for (const Vec4& value : cleared.values) {
        assert(value.x == 0.0f && value.y == 0.0f && value.z == 0.0f && value.w == 0.0f);
    }

    // 0x107179D0 reads +0x8 in mode 1 and +0xC in mode 0; without user data
    // both the scale and the colour alpha come from the same global.
    ConstantBank mode_one;
    upload_light(&bounded, 0, 1, mode_one, globals);
    assert(mode_one.values[color_0].x == 4.0f); // 0.5 * 4 * 2
    globals.global_one = 0.5f;
    ConstantBank default_scale;
    upload_light(&unbounded, 0, 0, default_scale, globals);
    assert(default_scale.values[color_0].x == 1.0f); // 1 * 1 * 0.5
    assert(default_scale.values[color_0].w == 0.5f);

    // At most five lights are uploaded; LightList::PushBack instances past
    // that limit never reach a constant slot.
    std::array<Light, 7> more;
    LightList many;
    for (std::size_t i = 0; i < more.size(); ++i) {
        more[i] = Light{LightType::point, true, &bounded_decay,
                        {static_cast<float>(i), 0, 0}, &data, {1, 1, 1, 1}};
        many.entries.push_back(&more[i]);
    }
    ConstantBank truncated;
    upload_vertex_lights(many, true, truncated, globals);
    assert(truncated.values[position_4].x == 4.0f);
    assert(truncated.values[color_4].x == 3.0f); // 1 * 1 * scale mode 0

    return 0;
}
