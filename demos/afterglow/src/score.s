| AFTERGLOW: 68000 / SCSP. Command word at $400 = chapter + 1.
| The SH-2 never has to wake up to play an individual note.
    .text
    .long   0x00000ff0
    .long   start
    .org    0x100
start:
    move.w  #0x2700,%sr
    lea     0x100000,%a6
    move.w  #0x020f,0x400(%a6)
    move.w  #0,0x41e(%a6)
    moveq   #0,%d7
    moveq   #0,%d6
idle:
    move.w  0x400,%d0
    beq.s   idle
cue:
    andi.w  #15,%d0
    clr.w   0x400
    subq.w  #1,%d0
    lsl.w   #2,%d0
    lea     0x1000,%a1
    movea.l 0(%a1,%d0.w),%a0
    moveq   #0,%d7
tick:
    | Timer A, SCSP sample clock / 32. Alternate reloads for ~120 BPM.
    move.w  #0x554,%d1
    addi.b  #68,%d6
    bcc.s   load
    subq.w  #1,%d1
load:
    move.w  %d1,0x418(%a6)
    move.w  #0x40,0x422(%a6)
    move.w  %d7,0x402
    addq.w  #1,%d7
    move.w  (%a0)+,%d5
    bmi.s   idle
    beq.s   wait
    subq.w  #1,%d5
note:
    move.w  (%a0)+,%d0
    lea     0(%a6,%d0.w),%a1
    move.w  #0x1000,(%a1)
    | Leave one sample clock for key-off to take effect.
    moveq   #31,%d1
rest:
    dbra    %d1,rest
    move.w  (%a0)+,2(%a1)
    move.w  (%a0)+,6(%a1)
    move.w  #31,8(%a1)
    move.w  #0x3c1f,10(%a1)
    move.w  (%a0)+,12(%a1)
    move.w  (%a0)+,16(%a1)
    move.w  (%a0)+,22(%a1)
    move.w  (%a0)+,(%a1)
    dbra    %d5,note
wait:
    move.w  0x400,%d0
    bmi     cue
    move.w  0x420(%a6),%d0
    btst    #6,%d0
    beq.s   wait
    bra     tick
