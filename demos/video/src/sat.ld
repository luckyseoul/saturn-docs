OUTPUT_ARCH(sh)
ENTRY(_entry)
SECTIONS {
  . = 0x06004000;
  .text : { KEEP(*(.entry)) *(.text*) }
  .rodata ALIGN(16) : { *(.rodata*) }
  .data ALIGN(16) : { *(.data*) }
  .bss ALIGN(4) (NOLOAD) : { __start_bss = .; *(.bss*) *(COMMON) . = ALIGN(4); __end_bss = .; }
  ASSERT(. <= 0x06010000, "program overlaps the codebooks")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
