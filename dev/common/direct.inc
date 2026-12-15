; Mode 0. The NES CPU drives simulation, drawing and sound.
.include "mmcx.inc"
DEMO_MODE = 0
.segment "HEADER"
    .byte "NES",$1a,2,1,MMCX_HDR_FLAGS6,MMCX_HDR_FLAGS7,MMCX_HDR_BYTE8
    .byte 0,0,0,0,0,0,0
.include "boot.inc"
.segment "CHARS"
    .byte 0
.segment "VECTORS"
    .word nmi_handler,reset_handler,irq_handler

px = MMCX_CAN_X
py = MMCX_CAN_Y
ink = MMCX_CAN_PIXEL
pal = MMCX_CAN_ATTR
.segment "ZEROPAGE"
tx: .res 1
ty: .res 1
strptr: .res 2
index: .res 1
row: .res 1
digit: .res 1

.macro label_at xpos,ypos,msg
    .local string
    .pushseg
    .segment "RODATA"
string: .asciiz msg
    .popseg
    lda #xpos
    sta tx
    lda #ypos
    sta ty
    lda #<string
    sta strptr
    lda #>string
    sta strptr+1
    jsr print
.endmacro

.segment "CODE"
reset_handler:
    ldx #$ff
    txs
    jsr nes_boot
    lda #1                  ; disable auto-tick before drawing
    sta MMCX_CTRL
    jsr wait_nmi
    jmp init

; Publish only finished buffers, even when a redraw took several frames.
show:
    jsr wait_nmi
    lda #3
    sta MMCX_CTRL
    rts

; X selects a pentatonic note on the expansion triangle.
note:
    lda periods,x
    sta MMCX_AUD0_LO
    lda #$a0
    sta MMCX_AUD0_HI
    lda #9
    sta MMCX_AUD0_VOL
    rts

print:
    ldy #0
@next:
    lda (strptr),y
    beq @done
    sty index
    jsr glyph
    ldy index
    iny
    bne @next
@done:
    rts

; A = 0..99
number:
    ldx #0
@ten:
    cmp #10
    bcc @ones
    sbc #10
    inx
    bne @ten
@ones:
    sta digit
    txa
    ora #'0'
    jsr glyph
    lda digit
    ora #'0'
glyph:
    cmp #' '
    beq @advance
    sec
    sbc #'0'
    sta row
    asl
    asl
    adc row
    tax
    lda ty
    sta row
    ldy #5
@line:
    lda row
    sta py
    lda tx
    sta px
    lda font,x
    sta ink
    lsr
    lsr
    sta ink
    lsr
    lsr
    sta ink
    inc row
    inx
    dey
    bne @line
@advance:
    lda tx
    clc
    adc #5
    sta tx
    rts

.segment "RODATA"
periods: .byte 106,94,84,70,63,52,46,41,35,31
; 3x5 font starting at ASCII 0. Each pixel occupies two bits, leftmost in bits 0-1.
font:
    .byte 63,51,51,51,63 ; 0
    .byte 12,15,12,12,63 ; 1
    .byte 63,48,63,3,63 ; 2
    .byte 63,48,63,48,63 ; 3
    .byte 51,51,63,48,48 ; 4
    .byte 63,3,63,48,63 ; 5
    .byte 63,3,63,51,63 ; 6
    .byte 63,48,12,12,12 ; 7
    .byte 63,51,63,51,63 ; 8
    .byte 63,51,63,48,63 ; 9
    .byte 0,0,0,0,0 ; :
    .byte 0,0,0,0,0 ; ;
    .byte 0,0,0,0,0 ; <
    .byte 0,0,0,0,0 ; =
    .byte 0,0,0,0,0 ; >
    .byte 0,0,0,0,0 ; ?
    .byte 0,0,0,0,0 ; @
    .byte 12,51,63,51,51 ; A
    .byte 15,51,15,51,15 ; B
    .byte 63,3,3,3,63 ; C
    .byte 15,51,51,51,15 ; D
    .byte 63,3,15,3,63 ; E
    .byte 63,3,15,3,3 ; F
    .byte 63,3,51,51,63 ; G
    .byte 51,51,63,51,51 ; H
    .byte 63,12,12,12,63 ; I
    .byte 48,48,48,51,12 ; J
    .byte 51,51,15,51,51 ; K
    .byte 3,3,3,3,63 ; L
    .byte 51,63,63,51,51 ; M
    .byte 51,63,63,63,51 ; N
    .byte 63,51,51,51,63 ; O
    .byte 63,51,63,3,3 ; P
    .byte 63,51,51,63,48 ; Q
    .byte 63,51,15,51,51 ; R
    .byte 63,3,63,48,63 ; S
    .byte 63,12,12,12,12 ; T
    .byte 51,51,51,51,63 ; U
    .byte 51,51,51,51,12 ; V
    .byte 51,51,63,63,51 ; W
    .byte 51,51,12,51,51 ; X
    .byte 51,51,12,12,12 ; Y
    .byte 63,48,12,3,63 ; Z
.segment "CODE"
