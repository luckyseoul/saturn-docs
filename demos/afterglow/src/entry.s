    .section .entry,"ax"
    .global _entry
    .align 2
_entry:
    mov #0xf0,r0
    ldc r0,sr
    mov.l stack,r15
    mov.l ccr,r1
    mov #0x10,r0
    mov.b r0,@r1
    mov #1,r0
    mov.b r0,@r1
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
stack: .long 0x060ff000
ccr:   .long 0xfffffe92
first: .long __start_bss
limit: .long __end_bss
show:  .long _show

    .section .text
    .align 4
    .global _second
_second:
    mov #0xf0,r0
    ldc r0,sr
    mov.l second_stack,r15
    mov.l second_ccr,r1
    mov #0x10,r0
    mov.b r0,@r1
    mov #1,r0
    mov.b r0,@r1
    mov.l worker,r0
    jmp @r0
    nop
    .align 2
second_stack: .long 0x060fc000
second_ccr:   .long 0xfffffe92
worker:       .long _worker
