OUTPUT_FORMAT(elf64-x86-64)
ENTRY(offline_entry)
PHDRS {
    text PT_LOAD FLAGS(5);
    rodata PT_LOAD FLAGS(4);
    data PT_LOAD FLAGS(6);
    scratch PT_LOAD FLAGS(6);
    appspace PT_LOAD FLAGS(6);
}
SECTIONS {
    . = 0x200000;
    __text_start = .;
    .text : { KEEP(*(.text.entry)) *(.text .text.*) } :text
    . = ALIGN(0x1000);
    __ro_start = .;
    .rodata : { *(.rodata .rodata.*) } :rodata
    . = ALIGN(0x1000);
    __ro_end = .;
    .data : { *(.data .data.*) } :data
    ASSERT(. <= 0x600000, "payload crosses the boot page tables")
    . = 0x800000;
    __bss_start = .;
    .bss (NOLOAD) : { EXCLUDE_FILE (*lite.o *nexus.o *omni.o *lattice.o) *(.bss .bss.*) *(COMMON) } :scratch
    __bss_end = .;
    ASSERT(. <= 0x18000000, "kernel BSS crosses start of allocator")
    INCLUDE appspace.ld
    /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment) }
}
