# Non-quest item receipt adapters — MHXX 1.5.1

Update 2026-12-06: the pouch -> box list and the shared reward list widget (Meownster Hunters) were added after this note; see runtime/hle/itemreceipts.c. The widget adapter still needs device verification.

Implemented adapters are limited to guest-hunter result receipts and trade cargo receipts. Exploration/Meownster Hunters, generic NPC rewards and DLC gifts remain unresolved; no all-receipt claim is made.

`runtime/hle/itemreceipts.c` continues on a single in-game A trigger, waits 300 ms then repeats at 70 ms. Each hook invokes the original exactly once. Only the cursor and that update's input are temporarily adjusted; the native function handles all inventory writes, capacity checks and sounds. Selling states are excluded. B/directional input, state exit, source/dimension changes, lifecycle gaps and a refused transfer stop the sequence. A partial stack remains selected until cleared. The original may overwrite r0; the owner is retained before the call.

Guest hunter: update sub-function 0x90575c, state u32 +0x4c = 3 takes into the pouch, 4 sends to the box (both the same list update, 0x74dfc4; 5 is the sale). Item vector pointer +0x3c, count +0x40 (u16 ID/count, stride 4); cursor x/y/columns/rows/page at +0x90/+0x91/+0x92/+0x93/+0x94. Original send helper 0x905da8 indexes page×rows×columns+y×columns+x. Partial/full send paths 0x9061a4 and 0x9061cc. Pad is the relocated double pointer A_REWARDBOX_G_PAD, trigger +0x6bfc and direction +0x6c34.

Trade cargo: update sub-function 0x997f00, state byte +7 = 1 takes into the pouch, 2 sends to the box (the same list update, 0x74dfc4); 3 is the sale. Cached trigger/direction fields +0x80/+0x84 are populated by parent 0x9932bc, so changing only the shared pad would be ineffective. Cursor x/y/columns/rows/page +0x2ac/+0x2ad/+0x2ae/+0x2af/+0x2b0. The original assumes ten columns and up to nine rows, three trade orders. Manager comes from the double pointer GOT slot 0x1a5a82c. Item index i maps to manager+0xea4+(i/30)×0x88+0x10+(i%30)×4. Transfer callsite 0x998084; native helper 0x3929d4 selects the order. Page must be zero.

Do not repeat the general box function 0x398d60 globally: its count can be negative and it is also used by crafting. uUIReceive appears to implement network item handoff, not a verified common NPC receipt screen. The nearby 0x937db0 call belongs to Palico crafting, not Meownster Hunters.

Host test `tests/test_itemreceipts.c` checks guest multipage traversal, partial stacks, all three trade groups, input restoration, one original call per update, cancellation, selling exclusion, refused transfer, changed list and stale lifecycle. Device route verification is still required for these two new adapters; existing quest rewards retain their own adapter and tests.
