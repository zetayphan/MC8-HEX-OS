/* Internal relocatable link. Each domain is page-aligned and followed
   by a spare page. Subsequent ELF and PE links preserve this alignment. */
SECTIONS {
  .bss.solo12 ALIGN(4096) (NOLOAD) : ALIGN(4096) {
    __projects11 = .;
    *lattice.o(.bss.apps)
    __projects_end11 = .;
    . = ALIGN(. + 4096, 4096);
    __studio11 = .;
    *lattice.o(.bss.studio_net11 .bss.studio_book11)
    __studio_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __lab11 = .;
    *lattice.o(.bss.lab_net11 .bss.lab_book11 .bss.lab_pipe12)
    __lab_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __terminal11 = .;
    *lattice.o(.bss.tp_tabs .bss.tp_edit12 .bss.tp_saves .bss.tp_banks .bss.tp_local .bss.tp_params .bss.tp_marks .bss.tp_bundle .bss.tp_undo .bss.tp_files .bss.tp_pending .bss.tp_env .bss.tp_codes)
    __terminal_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __lattice11 = .;
    *lattice.o(.bss .bss.*)
    __lattice_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __nexus11 = .;
    *nexus.o(.bss .bss.*)
    __nexus_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __omni11 = .;
    *omni.o(.bss .bss.*)
    __omni_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __temp11 = .;
    *lite.o(.bss.az_plain .bss.az_source .bss.az_stage .bss.zip_buf .bss.ljson .bss.lout)
    __temp_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
    __lite11 = .;
    *lite.o(.bss .bss.*)
    __lite_end11 = ALIGN(4096);
    . = ALIGN(. + 4096, 4096);
  }
}
ASSERT(__projects_end11 - __projects11 == 0x600000, "project array size")
