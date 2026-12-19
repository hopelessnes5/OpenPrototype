// Readable behavioural reconstruction of the confirmed producer->consumer
// boundary around the view-record planes written by
//   0x10728E30  create/update a render view, returning its slot index
// in prototypeenginef.dll D331 (image base 0x10000000).
// Research model only: not the original source, not an ABI overlay and not
// code for injection into the game.
//
// Evidence (our own Ghidra project, read-only exports):
//   research/renderer/evidence/camera_view.txt
//     0x10754D50 decompile: stores DAT_111B8EC4 = FUN_10728E30(...,6,...),
//     sets DAT_11282ABC = 1. References show callers 10767F02, 1076874F.
//     0x10728E30 decompile: allocates slot from camera+0x1F4, writes record at
//     camera+slot*0xE0 (index +0x4A0, ..., planes start at +0x4B8 stride 0x10,
//     count at +0x548, eye +0x554..+0x55C, etc.).
//   research/renderer/evidence/camera_view_asm.txt
//     10728f2f LEA ECX,[EDI+0x4C0], followed by stores at [ECX-8] etc.,
//     confirms first plane destination at record+0x4B8.
//     10728e50/10728e64 confirm slot scan/set at camera+0x1F4.
//   research/renderer/evidence/view_record_consumer_xrefs.txt
//     0x1040DA90 (contains requested 0x1040DB63) calls 0x10728E30 and stores
//     result to param_1+0x510 (slot id retained by caller object).
//     0x10767E90 calls 0x10754D50 when param_1+0x1B0 == 0.
//     0x10768670: if DAT_11282ABC == 0 calls 0x10754D50(param_2,1); then calls
//     0x10754E60(param_2); later clears view via 0x10754B60.
//   research/renderer/evidence/view_record_consumer_decompile.txt
//     0x10754E60: iVar1=FUN_10710B40(); FUN_10728350(DAT_111B8EC4);
//     FUN_1060F670(iVar1+0x48+0xC0); FUN_1060F670(iVar1+0x48+0xB0);
//     DAT_11282ABC=0. (slot lifecycle consumer of the global view id)
//   research/renderer/evidence/view_record_consumer_10728350.txt
//     0x10728350 __thiscall(this,slot): if slot!=-1 clears per-slot cleanup
//     object at this+0xC04+slot*0xC and clears in-use byte at this+slot+0x1F4.
//   research/renderer/evidence/view_record_consumer_10728350_asm.txt
//     10728352 MOV EDI,[ESP+0xC]; 10728356 CMP EDI,-1; 10728359 MOV ESI,ECX;
//     10728360 LEA ECX,[ESI+EAX*4+0xC04] (A=slot*3); 1072837b MOV byte ptr
//     [EDI+ESI*1+0x1F4],0; 1072838e RET 0x4.
//
// Negative search (evidence scope): `rg -n "4C0|0x548" research/renderer/evidence`
// finds +0x4C0/+0x548 only in camera_view/light-order-camera producer evidence.
// No decompiled/asm evidence in research/renderer/evidence shows a read of the
// six float4 records from camera+slot*0xE0+0x4C0. This is a bounded evidence
// absence, not proof no consumer exists in the binary.
#include "camera_view.cpp"

#include <cstdint>

namespace prototype_research {

// Confirmed producer result carrier for the second observed caller.
// Evidence: 1040DA90 stores FUN_10728E30 result to param_1+0x510
// (view_record_consumer_xrefs.txt, requested 0x1040db63).
struct ViewSlotHolder1040DA90 {
    std::uint32_t view_slot_at_510 = no_view;
};

// Model of the observed 0x1040DA90 call shape: it passes 6 records from
// param_1+0x36C and eye from param_2+0xC0..+0xC8, then stores returned slot.
// The lock/copy/reset calls around the view creation are outside this scoped
// model (unknown/full behavior not modeled).
inline void create_view_and_store_slot_1040da90(Camera& camera,
                                                const ViewRequest& request,
                                                ViewSlotHolder1040DA90& holder) {
    holder.view_slot_at_510 = create_or_update_view(camera, request);
}

// Model of 0x10728350 (__thiscall camera, slot). Evidence:
//   - if slot == -1 returns (asm 10728356/1072835b)
//   - clears in-use byte at camera+slot+0x1F4 (asm 1072837b)
//   - performs per-slot cleanup at camera+0xC04+slot*0xC and lock operations
//     (asm/decompile show 0x1063D400/0x1063D290/0x1063D280). Lock/cleanup
//     objects are not modeled; only the slot-free observable is modeled.
inline void release_view_slot(Camera& camera, unsigned slot) {
    if (slot == no_view) return;
    if (slot >= max_views) return; // defensive bound; binary does not show it
    camera.in_use[slot] = false;
}

// Model of 0x10754E60. Evidence (view_record_consumer_decompile.txt):
//   iVar1 = FUN_10710B40(); FUN_10728350(DAT_111B8EC4);
//   FUN_1060F670(iVar1+0x48+0xC0); FUN_1060F670(iVar1+0x48+0xB0);
//   DAT_11282ABC = 0;
// The 0x1060F670 calls on view descriptors are side effects outside this
// model; the view-id consumption and ready-flag clear are modeled.
inline void end_view_frame(Camera& camera, ViewGlobals& globals) {
    release_view_slot(camera, globals.last_view_id);
    globals.view_ready = false;
    // The global slot id is not cleared by the observed 10754E60 body.
}

// Proven boundary summary (for tests/documentation):
// - Plane records are written by 10728E30 (producer) into camera view record.
// - 10754D50 publishes slot in DAT_111B8EC4 and readiness in DAT_11282ABC.
// - 10768670 gates on DAT_11282ABC then ensures view and calls 10754E60.
// - 10754E60 consumes DAT_111B8EC4 only to release the slot via 10728350.
// No evidence found for a reader of +0x4C0/+0x548 plane data.
struct ViewRecordBoundary {
    bool producer_writes_plane_records = true;
    bool slot_id_published_global = true;
    bool slot_release_consumer_confirmed = true;
    bool plane_record_data_reader_found = false;
};

} // namespace prototype_research
