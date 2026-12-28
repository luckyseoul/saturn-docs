| 68000 side: turn IMA ADPCM blocks into the two looping PCM rings. The SH-2 only drops compressed blocks into the queue.
| Tables are built by the SH-2: 89 rows of 16 entries {signed step, byte offset to the next row}.
    .equ TAB,   0x2000
    .equ QUEUE, 0x4000
    .equ LEFT,  0x10000
    .equ RIGHT, 0x20000
    .text
    .long 0x1000
    .long start
    .org 0x100
    .dc.w 0             | 0x100: blocks queued (SH-2)
    .dc.w 0             | 0x102: blocks decoded (68000)
    .dc.w 0             | 0x104: bytes per block, both channels
    .dc.w 0             | 0x106: samples per block / 8 - 1
    .dc.w 0             | 0x108: PCM bytes per block and channel
start:
    move.w  #0x2700,%sr
    moveq   #0,%d7              | decoded count
    moveq   #0,%d6              | ring block 0..11
wait:
    cmp.w   0x100,%d7
    beq.s   wait
    move.w  %d7,%d0             | queue slot 0..7
    andi.w  #7,%d0
    mulu    0x104,%d0
    lea     QUEUE,%a0
    adda.l  %d0,%a0
    move.w  %d6,%d0
    mulu    0x108,%d0
    move.l  %d0,%d5
    lea     LEFT,%a1
    adda.l  %d5,%a1
    bsr.s   channel
    lea     RIGHT,%a1
    adda.l  %d5,%a1
    bsr.s   channel
    addq.w  #1,%d6
    cmpi.w  #12,%d6
    bne.s   1f
    moveq   #0,%d6
1:  addq.w  #1,%d7
    move.w  %d7,0x102
    bra.s   wait

channel:
    move.w  (%a0)+,%d3          | predictor
    moveq   #0,%d0
    move.b  (%a0)+,%d0          | step index
    addq.l  #1,%a0
    lsl.w   #6,%d0
    lea     TAB,%a2
    adda.w  %d0,%a2
    move.w  0x106,%d4
    .macro nib shift
    .if \shift
    move.w  %d2,%d0
    lsr.w   #2,%d0
    andi.w  #0x3c,%d0
    .else
    andi.w  #15,%d2
    add.w   %d2,%d2
    add.w   %d2,%d2
    move.w  %d2,%d0
    .endif
    add.w   0(%a2,%d0.w),%d3
    bvc.s   9f
    smi     %d3                 | overflow flips the sign: negative now means it went past +32767
    ext.w   %d3
    eori.w  #0x8000,%d3
9:  adda.w  2(%a2,%d0.w),%a2
    move.w  %d3,(%a1)+
    .endm
2:
    .rept 4
    moveq   #0,%d2
    move.b  (%a0)+,%d2
    nib 1
    nib 0
    .endr
    dbra    %d4,2b
    rts
