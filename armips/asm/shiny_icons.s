.nds
.thumb
.open "base/arm9.bin", 0x02000000
// Pass the actual party member to ShinyIcon_Palette instead of its species.
// The creation routine already keeps it at sp+0x10 for the egg check.
.org 0x0207EC62
    ldr r0, [sp, #0x10]
.org 0x0207EC98
    ldr r0, [sp, #0x10]
// During refresh r7 holds the mon here but is reused later for VRAM.
// Both palette calls reload their first argument from this old species slot.
.org 0x0207ECFC
    str r7, [sp, #0xC]
.close
