! Slave start, slave input capture interrupt, and the SLEEP the slave idles on.
    .text
    .align 2
    .global _sched_slave_entry
_sched_slave_entry:
    mov #0xf0,r0
    ldc r0,sr
    mov.l ccr,r1
    mov #0x10,r0
    mov.b r0,@r1        ! purge
    mov #0x01,r0
    mov.b r0,@r1        ! cache on, four ways
    mov.l stack,r15
    mov.l main,r0
    jmp @r0
    nop

! FRT input capture, raised by the master's write to 0x21000000.
! If the interrupt arrived after the slave checked the queue but before it
! executed SLEEP, step the saved PC over the SLEEP so no wake-up is lost.
    .align 2
    .global _sched_ici
_sched_ici:
    mov.l r0,@-r15
    mov.l r1,@-r15
    mov.l ftcsr,r1
    mov.b @r1,r0
    and #0x7f,r0
    mov.b r0,@r1        ! clear ICF
    mov.l @(8,r15),r0   ! interrupted PC
    mov.l sleeppc,r1
    cmp/eq r0,r1
    bf 1f
    add #2,r0
    mov.l r0,@(8,r15)
1:
    mov.l @r15+,r1
    mov.l @r15+,r0
    rte
    nop

    .align 2
    .global _sched_sleep_here
_sched_sleep_here:
    sleep
    rts
    nop

    .align 2
    .global _sched_stray
_sched_stray:
    rte
    nop

    .align 2
stack:   .long 0x060fd000
ccr:     .long 0xfffffe92
main:    .long _sched_slave_main
ftcsr:   .long 0xfffffe11
sleeppc: .long _sched_sleep_here
