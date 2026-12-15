; Lumen - turn off the whole grid. Every board is built from legal presses.
.include "../../common/direct.inc"
.segment "ZEROPAGE"
cursor: .res 1
level: .res 1
moves: .res 1
won: .res 1
fade: .res 1
cell: .res 1
left: .res 1
top: .res 1
shade: .res 1
.segment "BSS"
lights: .res 25
solution: .res 25
.segment "CODE"
init:
    lda #1
    sta level
load:
    lda #12
    sta cursor
    lda #0
    sta won
    sta moves
    ldx #24
@clear:
    sta lights,x
    sta solution,x
    dex
    bpl @clear
    lda level
    asl
    asl
    asl
    tay
@seed:
    ldx levels-8,y
    bmi redraw
    jsr press
    iny
    tya
    and #7
    bne @seed
redraw:
    jsr render
    jsr show
poll:
    jsr wait_nmi
    lda fade
    beq :+
    dec fade
    lda fade
    sta MMCX_AUD0_VOL
:
    jsr read_pad1
    lda pad1_new
    beq poll
    and #$10
    bne load
    lda pad1_new
    and #$20
    bne next
    lda won
    beq play
    lda pad1_new
    bpl poll
next:
    inc level
    lda level
    cmp #13
    bcc load
    jmp init
play:
    ldx cursor
    bit pad1_new
    bmi toggle
    bvc move
    ldx #0
@hint:
    lda solution,x
    bne select
    inx
    cpx #25
    bne @hint
    beq poll
move:
    lda pad1_new
    lsr
    bcc :+
    lda east,x
    tax
    jmp select
:
    lsr
    bcc :+
    lda west,x
    tax
    jmp select
:
    lsr
    bcc :+
    lda south,x
    tax
    jmp select
:
    lda north,x
    tax
select:
    stx cursor
    lda #3
    sta MMCX_AUD_PERC
    jmp redraw
toggle:
    jsr press
    lda moves
    cmp #99
    bcs :+
    inc moves
:
    ldx #24
@check:
    lda lights,x
    bne @playing
    dex
    bpl @check
    inc won
    lda #1
    sta MMCX_AUD_PERC
    ldx #9
    bne @sound
@playing:
    lda cursor
    and #7
    tax
@sound:
    jsr note
    lda #10
    sta fade
    jmp redraw

; XOR the same move into the solution. Pressing the remaining set in
; any order undoes the seed and every player move, even after mistakes.
press:
    lda solution,x
    eor #1
    sta solution,x
    jsr flip
    stx tmp0
    lda col,x
    beq :+
    dex
    jsr flip
    ldx tmp0
:
    lda col,x
    cmp #4
    beq :+
    inx
    jsr flip
    ldx tmp0
:
    cpx #5
    bcc :+
    lda north,x
    tax
    jsr flip
    ldx tmp0
:
    cpx #20
    bcs :+
    lda south,x
    tax
    jsr flip
:
    rts
flip:
    lda lights,x
    eor #1
    sta lights,x
    rts

render:
    lda #0
    sta MMCX_CAN_CLEAR
    lda #3
    sta pal
    label_at 33,17,"LUMEN"
    label_at 110,17,"GRID "
    lda level
    jsr number
    label_at 184,17,"MOVE "
    lda moves
    jsr number
    lda won
    beq playing
    label_at 76,211,"ALL DARK   A ADVANCES"
    jmp board
playing:
    label_at 48,211,"A FLIP    B HINT    START RESET"
board:
    ldx #24
@cell:
    stx cell
    lda xpos,x
    sta left
    lda ypos,x
    sta top
    lda lights,x
    sta pal
    tay
    lda center,y
    sta shade
    ldy #0
@lens:
    tya
    clc
    adc top
    sta py
    lda left
    clc
    adc inset,y
    sta px
    lda #1
    sta ink
    lda rim,y
    sta ink
    ldx width,y
    lda shade
@fill:
    sta ink
    dex
    bne @fill
    lda rim,y
    sta ink
    lda #1
    sta ink
    iny
    cpy #16
    bne @lens
    ldx cell
    lda lights,x
    beq @cursor
    lda top
    clc
    adc #4
    sta py
    lda left
    clc
    adc #5
    sta px
    lda #3
.repeat 6
    sta ink
.endrepeat
@cursor:
    cpx cursor
    bne @next
    lda #2
    sta pal
    ldy #0
@corners:
    lda top
    clc
    adc cy,y
    sta py
    lda left
    sec
    sbc #5
    sta px
    lda #3
    sta ink
    sta ink
    cpy #2
    bcs :+
.repeat 5
    sta ink
.endrepeat
:
    lda left
    clc
    adc cx,y
    sta px
    lda #3
    sta ink
    sta ink
    cpy #2
    bcs :+
.repeat 5
    sta ink
.endrepeat
:
    iny
    cpy #6
    bne @corners
@next:
    dex
    bmi :+
    jmp @cell
:
    rts
.segment "RODATA"
palette_bg:
    .byte $0f,$01,$11,$21, $0f,$06,$27,$30
    .byte $0f,$0c,$2c,$3b, $0f,$03,$23,$30
center: .byte 0,2
inset: .byte 5,3,2,1,1,0,0,0,0,0,0,1,1,2,3,5
width: .byte 2,6,8,10,10,12,12,12,12,12,12,10,10,8,6,2
rim: .byte 2,2,3,3,3,3,2,2,2,2,2,2,2,2,2,2
cx: .byte 14,14,19,19,19,19
cy: .byte 251,20,252,253,18,19
col:
.repeat 25,I
    .byte I .mod 5
.endrepeat
xpos:
.repeat 25,I
    .byte 56+(I .mod 5)*32
.endrepeat
ypos:
.repeat 25,I
    .byte 48+(I/5)*32
.endrepeat
east:
.repeat 25,I
    .byte I/5*5+((I+1) .mod 5)
.endrepeat
west:
.repeat 25,I
    .byte I/5*5+((I+4) .mod 5)
.endrepeat
north:
.repeat 25,I
    .byte (I+20) .mod 25
.endrepeat
south:
.repeat 25,I
    .byte (I+5) .mod 25
.endrepeat
levels:
    .byte 12,255,0,0,0,0,0,0
    .byte 6,18,255,0,0,0,0,0
    .byte 11,12,13,255,0,0,0,0
    .byte 0,4,20,24,255,0,0,0
    .byte 7,11,13,17,255,0,0,0
    .byte 1,6,8,15,23,255,0,0
    .byte 2,5,9,12,22,255,0,0
    .byte 0,7,10,14,17,24,255,0
    .byte 3,8,11,12,13,21,255,0
    .byte 2,4,7,11,17,19,22,255
    .byte 1,3,6,8,16,18,21,23
    .byte 0,6,7,9,11,12,18,22
