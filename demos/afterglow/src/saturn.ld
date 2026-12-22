OUTPUT_ARCH(sh)
ENTRY(_entry)
PHDRS { code PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS {
  . = 0x06004000;
  .text : { KEEP(*(.entry)) *(.text*) } :code
  .rodata ALIGN(4) : { *(.rodata*) }
  .data ALIGN(4) : { *(.data*) } :data
  .bss ALIGN(4) (NOLOAD) : {
      __start_bss = .;
      *(.bss*) *(COMMON)
      . = ALIGN(4);
      __end_bss = .;
  } :data
  ASSERT(. <= 0x060f0000, "Leave 64 KiB free for stacks and system")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
