/* Demand-backed ranges. Each range starts in its own page-directory slot.
   A final unmapped page after each section catches end overruns. */
. = 0x60000000;
.appspace (NOLOAD) : {
    __projects11 = .;
    *lattice.o(.bss.apps)
    __projects_end11 = .;
    . = ALIGN(0x200000);
    __studio11 = .;
    *lattice.o(.bss.studio_net11 .bss.studio_book11)
    __studio_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __lab11 = .;
    *lattice.o(.bss.lab_net11 .bss.lab_book11 .bss.lab_pipe12)
    __lab_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __terminal11 = .;
    *lattice.o(.bss.tp_tabs .bss.tp_edit12 .bss.tp_saves .bss.tp_banks .bss.tp_local .bss.tp_params .bss.tp_marks .bss.tp_bundle .bss.tp_undo .bss.tp_files .bss.tp_pending .bss.tp_env .bss.tp_codes)
    __terminal_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __lattice11 = .;
    *lattice.o(.bss .bss.*)
    __lattice_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __nexus11 = .;
    *nexus.o(.bss .bss.*)
    __nexus_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __omni11 = .;
    *omni.o(.bss .bss.*)
    __omni_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __temp11 = .;
    *lite.o(.bss.az_plain .bss.az_source .bss.az_stage .bss.zip_buf .bss.ljson .bss.lout)
    __temp_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 0x200000);
    __lite11 = .;
    *lite.o(.bss .bss.*)
    __lite_end11 = ALIGN(4096);
} :appspace
ASSERT(__projects_end11 - __projects11 == 0x600000, "project array layout")
ASSERT(__lite_end11 < 0x80000000, "private area exceeds small code model")
