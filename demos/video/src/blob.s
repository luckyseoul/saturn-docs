    .section .rodata
    .balign 4
    .global _sound_bin, _sound_end
_sound_bin:
    .incbin "build/sound.bin"
    .balign 2
_sound_end:
