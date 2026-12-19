#include "../view_record_consumer.cpp"

#include <cassert>

using namespace prototype_research;

int main() {
    // Producer contract (10728E30): writes 6 float4 records starting at +0x4B8
    // 0x10-byte stride and stores count 6 at +0x548.
    // Evidence: camera_view.txt lines showing puVar8 = (iVar1 + 0x4c0),
    // 4-float copies with 0x10 stride, and *(uint*)(iVar1+0x548)=param_5;
    // camera_view_asm.txt 10728f2f LEA ECX,[EDI+0x4c0].
    Camera camera;
    camera.state.word_18 = 0x11;
    camera.state.word_48 = 0x22;
    camera.primary_view.word_8 = 0xAA;
    camera.secondary_view.word_8 = 0xBB;
    camera.word_18 = 0xCC;
    camera.pointer_begin = 0;
    camera.pointer_end = 8; // (8-0)/4 == 2

    ViewSource source{};
    source.eye = {1.0f, 2.0f, 3.0f};
    for (unsigned i = 0; i < view_plane_count; ++i) {
        for (unsigned c = 0; c < 4; ++c) {
            source.planes.by_id[view_plane_ids[i]].values[c] =
                static_cast<float>(1000 + i * 16 + c);
        }
    }

    ViewRequest request;
    request.state = &camera.state;
    request.primary = &camera.primary_view;
    request.secondary = &camera.secondary_view;
    request.camera_word_18 = camera.word_18;
    request.light_pointer_count = (camera.pointer_end - camera.pointer_begin) / 4u;
    request.eye = source.eye;
    for (unsigned i = 0; i < view_plane_count; ++i) {
        request.view_planes[i] = source.planes.get(view_plane_ids[i]);
    }

    unsigned slot = create_or_update_view(camera, request);
    assert(slot == 0);
    const ViewRecord& r = camera.records[slot];
    assert(r.index == 0);
    assert(r.view_plane_count == 6); // +0x548
    // Stride/layout: 6 records * 4 floats, contiguous in record storage.
    assert(r.view_planes.size() == 6);
    assert(sizeof(r.view_planes[0]) == sizeof(Float4));
    assert(sizeof(Float4) == 4 * sizeof(float));
    assert(r.view_planes[0].values[0] == 1000.0f);
    assert(r.view_planes[0].values[3] == 1003.0f);
    assert(r.view_planes[1].values[0] == 1016.0f);
    assert(r.view_planes[5].values[3] == 1083.0f);
    // stride 0x10 bytes between records (4 floats)
    const auto* base = reinterpret_cast<const unsigned char*>(r.view_planes.data());
    const auto* next = reinterpret_cast<const unsigned char*>(&r.view_planes[1]);
    assert((next - base) == 0x10);

    // Slot selection (10728E30): scans 8 slots at camera+0x1F4 for first free,
    // sets in-use, returns slot; returns 0xFFFFFFFF when full.
    // Evidence: camera_view_asm.txt 10728e50/10728e64/10728e3d.
    Camera cam2;
    for (unsigned i = 0; i < max_views; ++i) {
        unsigned s = create_or_update_view(cam2, request);
        assert(s == i);
        assert(cam2.in_use[i]);
    }
    assert(create_or_update_view(cam2, request) == no_view);

    // Second observed producer path (1040DA90): stores returned slot to
    // holder+0x510. Evidence: view_record_consumer_xrefs.txt.
    Camera cam3;
    ViewSlotHolder1040DA90 holder;
    assert(holder.view_slot_at_510 == no_view);
    create_view_and_store_slot_1040da90(cam3, request, holder);
    assert(holder.view_slot_at_510 == 0);
    assert(cam3.in_use[0]);

    // Confirmed slot-id consumer / lifecycle (10754E60 -> 10728350):
    // 10754E60 reads DAT_111B8EC4 and passes to 10728350, clears DAT_11282ABC.
    // 10728350 clears in-use byte at camera+slot+0x1F4 when slot != -1.
    // Evidence: view_record_consumer_decompile.txt, view_record_consumer_10728350_asm.txt.
    ViewGlobals globals;
    globals.last_view_id = 0;
    globals.view_ready = true;
    assert(cam3.in_use[0]);
    end_view_frame(cam3, globals);
    assert(!cam3.in_use[0]);      // 10728350 clears in-use
    assert(!globals.view_ready);  // 10754E60 clears DAT_11282ABC
    assert(globals.last_view_id == 0); // 10754E60 does not clear DAT_111B8EC4

    // Release of no_view is a no-op (10728350 cmp edi,-1; jz ret).
    Camera cam4;
    ViewGlobals g4;
    g4.last_view_id = no_view;
    g4.view_ready = true;
    end_view_frame(cam4, g4);
    assert(!g4.view_ready);
    assert(g4.last_view_id == no_view);
    for (bool used : cam4.in_use) assert(!used);

    // Boundary statement: producer writes plane records; no evidence found for
    // a reader of +0x4B8/+0x548 plane data in research/renderer/evidence.
    ViewRecordBoundary boundary;
    assert(boundary.producer_writes_plane_records);
    assert(boundary.slot_id_published_global);
    assert(boundary.slot_release_consumer_confirmed);
    assert(!boundary.plane_record_data_reader_found);

    return 0;
}
