    .section .rodata
    .balign 4
    .global _driver, _driver_end
_driver:
    .incbin "build/score.bin"
_driver_end:
