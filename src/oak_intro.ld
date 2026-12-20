OUTPUT_ARCH(arm)
ENTRY(OakChoices)
OakDialog = 0x021E611D;
SECTIONS {
    /* Original overlay 53 ends at 0x021E88A0 and has no BSS. */
    . = 0x021E88A0;
    .text : {
        KEEP(*(.oak_entry))
        *(.text*) *(.rodata*) *(.data*)
        . = ALIGN(4);
        LONG(SIZEOF(.bss))
        LONG(0x314B414F)
        LONG(0)
    }
    .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); }
    ASSERT(. < 0x021F9380, "Oak picker exceeds reserved overlay space")
}
