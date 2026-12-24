ENTRY(sim_draw)
SECTIONS {
  . = 0x10000;
  .text : { *(.literal .literal.* .text .text.*) *(.init .fini) }
  .rodata : { *(.rodata .rodata.*) *(.gcc_except_table .gcc_except_table.*) *(.eh_frame*) *(.xt_except_table*) }
  .init_array : { __init_array_start = .; KEEP(*(SORT(.init_array.*) .init_array .ctors)) __init_array_end = .; }
  .data : { *(.data .data.*) }
  .bss : { *(.bss .bss.* COMMON) }
  . = ALIGN(16);
  _end = .;
  /DISCARD/ : { *(.xtensa.info) *(.comment) *(.xt.*) }
}
