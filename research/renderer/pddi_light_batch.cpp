// Readable behavioural reconstruction of 0x10766470, the pddi spot-light
// batch submission in prototypeenginef.dll D331. Image base 0x10000000.
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game.
//
// Evidence extracted from our own Ghidra project on 13 December 2026:
//   research/renderer/evidence/pddi_light_batch.txt     (decompiled function)
//   research/renderer/evidence/pddi_light_batch_asm.txt (instruction check)
// The instructions refute the external claim that this range is a std::sort
// instance: no sort call appears here. They confirm a 64-pointer candidate
// array (CMP ECX,0x100), the radius rejection (COMISS), the type-4 check at
// +0x18C, groups of three (CMP ECX,0xC) and two vtable draw paths selected
// by thunk_FUN_10204c10(9). Offsets +0x90/+0x94/+0x98/+0xA0/+0xCC of the
// pass context are instruction-confirmed; their names are not.
#include "light_selection.cpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace prototype_research {

// The eye sphere filled by 0x107112F0: centre x/y/z and an extra radius.
using EyeSphere = Vec4;

// 0x1075B390 returns a spot's sphere: centre x/y/z and radius at +0xC.
using LightSphere = Vec4;

struct SubmissionGlobals {
    float scale = 1.0f;      // DAT_10D94CC4; static value not read
    std::uint32_t flags_17c = 0; // DAT_1127F354 + 0x17C
};

// The unknown vtable/pddi work is injected so a test can observe grouping.
struct BatchServices {
    virtual ~BatchServices() = default;
    virtual EyeSphere eye_sphere() = 0;
    virtual LightSphere light_sphere(const Light& light) = 0;
    virtual void upload_light(const Light& light, unsigned slot, int mode) = 0;
    virtual void clear_three_constant_slots() = 0;
    virtual bool simple_path() = 0;
    virtual void draw_simple(float scale) = 0;
    virtual void draw_with_matrices(float scale) = 0;
};

// Model of 0x10766470. The original collects into a heap array of 0x800
// bytes (512 pointers), then filters into a 64-entry stack array (0x100
// bytes). The heap array is represented by a vector here; allocation and
// freeing are not observable behaviour for this model.
void submit_spot_light_batch(const std::vector<const Light*>& collected,
                             SubmissionGlobals& globals,
                             BatchServices& services) {
    // Both flag bits are cleared before any work.
    globals.flags_17c &= ~0x4u;
    globals.flags_17c &= ~0x2u;

    const EyeSphere eye = services.eye_sphere();
    std::vector<const Light*> selected;
    for (const Light* light : collected) {
        if (light == nullptr) continue;
        if (selected.size() == 64) break;

        const LightSphere sphere = services.light_sphere(*light);
        const float dx = sphere.x - eye.x;
        const float dy = sphere.y - eye.y;
        const float dz = sphere.z - eye.z;
        const float combined = sphere.w + eye.w;
        if (combined * combined < dx * dx + dy * dy + dz * dz) continue;
        if (light->type != LightType::spot) continue;
        selected.push_back(light);
    }

    // Groups of at most three. The three constant slots are cleared before
    // every group, including a trailing partial group, and the slot index
    // passed to 0x1076B040 restarts at zero for each group.
    for (std::size_t group = 0; group < selected.size(); group += 3) {
        services.clear_three_constant_slots();
        const std::size_t count = std::min<std::size_t>(3, selected.size() - group);
        for (std::size_t slot = 0; slot < count; ++slot) {
            services.upload_light(*selected[group + slot], static_cast<unsigned>(slot), 0);
        }
        if (services.simple_path()) {
            services.draw_simple(globals.scale);
        } else {
            services.draw_with_matrices(globals.scale);
        }
    }
}

} // namespace prototype_research
