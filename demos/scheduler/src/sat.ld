OUTPUT_ARCH(sh)
ENTRY(_entry)
SECTIONS {
  . = 0x06004000;
  .text : { KEEP(*(.entry)) *(.text*) }
  .rodata ALIGN(16) : { *(.rodata*) }
  .data ALIGN(16) : { *(.data*) }
  .bss ALIGN(16) (NOLOAD) : { __start_bss = .; *(.bss*) *(COMMON) . = ALIGN(4); __end_bss = .; }
  ASSERT(. <= 0x060f0000, "program runs into the stacks")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
