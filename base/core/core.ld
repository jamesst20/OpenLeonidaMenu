/* A flat image linked at 0. The loader copies it into the game, moves the addresses that
 * ol_relocations_* lists, and calls the functions below through its hooks. */
ENTRY(ol_core_tick)
EXTERN(ol_core_controller ol_core_pad ol_core_render ol_core_image ol_core_sound ol_boot_host)

SECTIONS {
    . = 0;

    .text : { *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data.rel.ro : { *(.data.rel.ro .data.rel.ro.*) }

    /* The loader writes its trampolines here. Up to the next line that says writable, the memory can be run but not
     * written once the core is in place, and from there on it is the other way round. */
    . = ALIGN(16);
    ol_trampolines = .;
    . += 0x400;
    . = ALIGN(0x4000);
    ol_writable_start = .;
    .data : { *(.data .data.*) }

    . = ALIGN(8);
    ol_relocations_start = .;
    .relr.dyn : { *(.relr.dyn) }
    ol_relocations_end = .;

    .bss (NOLOAD) : { *(.bss .bss.* COMMON) }
    ol_image_end = .;

    .rela.dyn : { *(.rela.*) }
    ASSERT(SIZEOF(.rela.dyn) == 0, "the core has relocations that the loader cannot apply")

    /DISCARD/ : { *(.eh_frame) *(.comment) *(.note*) }
}
