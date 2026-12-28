    .section .entry,"ax"
    .global _entry
    .align 2
_entry:
    mov #0xf0,r0
    ldc r0,sr
    mov.l ccr,r1
    mov #0x10,r0
    mov.b r0,@r1
    mov #9,r0
    mov.b r0,@r1        ! cache on, two ways become RAM
    mov.l stack,r15
    mov.l first,r1
    mov.l limit,r2
    mov #0,r0
clear:
    cmp/hs r2,r1
    bt begin
    mov.l r0,@r1
    bra clear
    add #4,r1
begin:
    mov.l show,r0
    jmp @r0
    nop
    .align 2
stack: .long 0xc0000800
ccr:   .long 0xfffffe92
first: .long __start_bss
limit: .long __end_bss
show:  .long _main

    .text
    .align 4
    .global _second
_second:
    mov #0xf0,r0
    ldc r0,sr
    mov.l ccr2,r1
    mov #0x10,r0
    mov.b r0,@r1
    mov #9,r0
    mov.b r0,@r1
    mov.l stack2,r15
    mov.l work,r0
    jmp @r0
    nop
    .align 2
stack2: .long 0xc0000800
ccr2:   .long 0xfffffe92
work:   .long _worker
