// Module header, the fixed table of entry points that the patch in main jumps to, and the way back into main.
.section .crt0, "ax"
.global __module_start
.hidden __module_start
__module_start:
    .word 0
    .word __mod0 - __module_start
    .org 0x20
// Order must match HOOKS in tools/build.py. Each entry is one branch, 4 bytes.
.global elsa_entries
.hidden elsa_entries
elsa_entries:
    b hk_GetEquipState
    b hk_SetEquipState
    b hk_MoveToFront
    b hk_EarnedEnd
    b hk_EquippedEnd
    b hk_SizeFind
    b hk_FindText
    b hk_LoadProfile
    b hk_SaveProfile
    b hk_FindTextB
    b hk_Validate
    b hk_SetLastHuman
    b hk_AttachParent
    b hk_MovePairToFront
    b hk_LoadShape
    b hk_LoadShape
    b hk_LoadShape
    b hk_LoadShape
    b hk_SendPlayer
    b hk_FollowAttach
    b hk_SlideCount
    b hk_Locked
    b hk_StoredClothes
    b hk_StoredHats
    .org 0x80
__mod0:
    .ascii "MOD0"
    .word _DYNAMIC - __mod0
    .word __bss_start__ - __mod0
    .word __bss_end__ - __mod0
    .word 0
    .word 0
    .word __module_object - __mod0

.text
// orig_X: runs the instruction that the patch replaced, then goes on in main. The addresses are filled in by Init().
.macro ORIG name, slot, insn:vararg
.global orig_\name
.hidden orig_\name
.type orig_\name, %function
orig_\name:
    \insn
    adrp x16, g_back + 8*\slot
    ldr  x16, [x16, #:lo12:g_back + 8*\slot]
    br   x16
.endm
    ORIG GetEquipState, 0, sub sp, sp, #0x70
    ORIG SetEquipState, 1, sub sp, sp, #0x80
    ORIG MoveToFront,   2, sub sp, sp, #0x70
    ORIG LoadProfile,   7, sub sp, sp, #0xd0
    ORIG SaveProfile,   8, sub sp, sp, #0x70
    ORIG SizeFind,      5, ldr x9, [x1]
    ORIG FindText,      6, ldr x9, [x0]
    ORIG FindTextB,     9, ldr x9, [x0]
    ORIG Validate,     10, sub sp, sp, #0xc0
    ORIG SetLastHuman, 11, sub sp, sp, #0x60
    ORIG MovePairToFront, 13, sub sp, sp, #0x70
    ORIG SendPlayer,   14, stp x29, x30, [sp, #-0x60]!
    ORIG FollowAttach, 15, sub sp, sp, #0x110

// Called in place of PlayerEquip_GetAttachParent (0xbe37a4): x0 = PlayerEquip, x1 = where the parent's category is, w26 = category, w28 = "waits for its parent".
// Added hats and masks hang on the player itself, like a head does. The game would hang a hat on the hair item, and a Mii has none.
hk_AttachParent:
    stp  x29, x30, [sp, #-0x20]!
    mov  x29, sp
    stp  x0, x1, [sp, #0x10]
    mov  w1, w26
    bl   HangsOnPlayer
    mov  w9, w0
    ldp  x0, x1, [sp, #0x10]
    ldp  x29, x30, [sp], #0x20
    cbz  w9, 1f
    mov  w9, #-1
    str  w9, [x1]
    mov  w28, wzr
1:  adrp x16, g_back + 8*12
    ldr  x16, [x16, #:lo12:g_back + 8*12]
    br   x16

// End of GetClothesEarnedOrder / GetClothesEquippedOrder: x20 is the list that the page shows.
hk_EarnedEnd:
    mov  x0, x20
    bl   AppendAdded
    adrp x16, g_back + 8*3
    ldr  x16, [x16, #:lo12:g_back + 8*3]
    br   x16
hk_EquippedEnd:
    mov  x0, x20
    bl   AppendAdded
    adrp x16, g_back + 8*4
    ldr  x16, [x16, #:lo12:g_back + 8*4]
    br   x16

// MessageFile_FindText returns 0x18 bytes through x8.
.macro TEXT name
hk_\name:
    stp  x29, x30, [sp, #-0x30]!
    mov  x29, sp
    stp  x0, x1, [sp, #0x10]
    str  x8, [sp, #0x20]
    mov  x2, x8
    bl   FindOwnText
    mov  w9, w0
    ldp  x0, x1, [sp, #0x10]
    ldr  x8, [sp, #0x20]
    ldp  x29, x30, [sp], #0x30
    cbz  w9, 1f
    ret
1:  b    orig_\name
.endm
    TEXT FindText
    TEXT FindTextB
// Same lookup for a different label: void CallFindText(MessageText* out, const void* file, const char* label)
.global CallFindText
.hidden CallFindText
CallFindText:
    mov  x8, x0
    mov  x0, x1
    mov  x1, x2
    b    orig_FindText

// Before every save of an account the game goes through all items it knows and reads "owned" from the save (CheckSavedOutfitOrders 0x847ee4, pairs 0x8532a4).
// The save has one long row for all players: 150 outfits of player 1, then 150 of player 2 ... and nothing stops a number that is too high.
// So outfit 152 of player 1 was read as outfit 2 of player 2, and the game stopped as soon as two accounts played. These two stand in place of
// the call GameData_GetS32MemberElem(store, out, ref, key, item number - 1): behind the player's own part the answer is "found, not owned" (out is 0 already).
.macro STORED name, room
hk_\name:
    cmp  w4, #\room
    b.hs 1f
    adrp x16, g_main
    ldr  x16, [x16, #:lo12:g_main]
    mov  w17, #0xc444
    movk w17, #0x261, lsl #16
    add  x16, x16, x17
    br   x16
1:  mov  w0, #1
    ret
.endm
    STORED StoredClothes, 150
    STORED StoredHats, 147

.global _init
.hidden _init
_init:
    b    ElsaModuleInit
.global _fini
.hidden _fini
_fini:
    ret

.section .bss
.balign 16
.global __module_object
.hidden __module_object
__module_object: .space 0x400
