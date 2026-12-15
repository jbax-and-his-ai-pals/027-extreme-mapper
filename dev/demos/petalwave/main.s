; Petal Wave. Accumulate four reflections of a two-arm harmonograph.
.include "../../common/direct.inc"
.segment "ZEROPAGE"
phase: .res 1
arm: .res 1
ratio: .res 1
drift: .res 1
color: .res 1
freeze: .res 1
batch: .res 1
sx: .res 1
sy: .res 1
.segment "CODE"
init:
    lda #5
    sta ratio
    lda #1
    sta drift
restart:
    lda #0
    sta phase
    sta arm
    sta batch
    sta freeze
    sta MMCX_AUD0_VOL
    sta MMCX_AUD1_VOL
    jsr paper
    jsr show
    jsr paper
loop:
    jsr read_pad1
    lda pad1_new
    and #$20
    bne restart
    lda pad1_new
    and #$10
    beq :+
    lda freeze
    eor #1
    sta freeze
:
    lda pad1_new
    and #$80
    beq :+
    inc color
:
    lda pad1_new
    and #$40
    beq :+
    dec color
:
    lda pad1_new
    and #1
    beq :+
    inc ratio
    jmp normalize
:
    lda pad1_new
    and #2
    beq :+
    dec ratio
normalize:
    lda ratio
    and #15
    sta ratio
    jmp restart
:
    lda pad1_new
    and #8
    beq :+
    inc drift
    inc drift
    jmp restart
:
    lda pad1_new
    and #4
    beq :+
    dec drift
    dec drift
    jmp restart
:
    lda freeze
    beq draw
    lda #0
    sta MMCX_AUD0_VOL
    sta MMCX_AUD1_VOL
    jsr wait_nmi
    jmp loop

; Replay each stroke on the second buffer so both retain the whole drawing.
draw:
    lda phase
    pha
    lda arm
    pha
    jsr stroke
    jsr show
    pla
    sta arm
    pla
    sta phase
    jsr stroke
    inc batch
    lda batch
    and #15
    bne decay
    lda batch
    lsr
    lsr
    lsr
    lsr
    tax
    lda melody,x
    clc
    adc ratio
    and #7
    tax
    jsr note
    lda periods,x
    asl
    sta MMCX_AUD1_LO
    lda #$b0
    sta MMCX_AUD1_HI
    lda #3
    sta MMCX_AUD1_VOL
    jmp loop
decay:
    eor #15
    lsr
    sta MMCX_AUD0_VOL
    lsr
    lsr
    sta MMCX_AUD1_VOL
    jmp loop

paper:
    lda #0
    sta MMCX_CAN_CLEAR
    lda #3
    sta pal
    label_at 10,10,"PETAL WAVE"
    label_at 196,10,"ARM "
    lda ratio
    jsr number
    label_at 10,225,"AB INK"
    label_at 186,225,"START HOLD"
    rts

stroke:
    lda batch
    lsr
    lsr
    lsr
    clc
    adc color
    sta pal
    lda #40
    sta tmp0
@point:
    ldx phase
    ldy arm
    lda wave,x
    clc
    adc small,y
    sta sx
    lda wave+64,x
    clc
    adc small+64,y
    sec
    sbc #8
    sta sy
    sta py
    lda sx
    sta px
    lda #3
    sta ink
    lda #1
    sta ink
    lda #0
    sec
    sbc sx
    sta px
    lda #3
    sta ink
    lda #1
    sta ink
    lda #240
    sec
    sbc sy
    sta py
    lda sx
    sta px
    lda #3
    sta ink
    lda #1
    sta ink
    lda #0
    sec
    sbc sx
    sta px
    lda #3
    sta ink
    lda #1
    sta ink
    lda arm
    clc
    adc ratio
    inc phase
    bne :+
    clc
    adc drift
:
    sta arm
    dec tmp0
    bne @point
    rts
.segment "RODATA"
palette_bg:
    .byte $0f,$02,$12,$31, $0f,$04,$14,$24
    .byte $0f,$06,$16,$28, $0f,$0c,$2c,$30
melody: .byte 0,2,4,2, 0,3,5,7, 4,2,1,2, 3,1,0,4
; 256 samples plus a quarter period for cosine. Biases sum to 128.
wave:
    .byte 68,70,71,73,74,76,77,79,80,82,83,85,86,87,89,90
    .byte 92,93,95,96,97,99,100,101,102,104,105,106,107,108,110,111
    .byte 112,113,114,115,116,117,118,119,120,120,121,122,123,123,124,125
    .byte 125,126,126,127,127,128,128,128,129,129,129,130,130,130,130,130
    .byte 130,130,130,130,130,130,129,129,129,128,128,128,127,127,126,126
    .byte 125,125,124,123,123,122,121,120,120,119,118,117,116,115,114,113
    .byte 112,111,110,108,107,106,105,104,102,101,100,99,97,96,95,93
    .byte 92,90,89,87,86,85,83,82,80,79,77,76,74,73,71,70
    .byte 68,66,65,63,62,60,59,57,56,54,53,51,50,49,47,46
    .byte 44,43,41,40,39,37,36,35,34,32,31,30,29,28,26,25
    .byte 24,23,22,21,20,19,18,17,16,16,15,14,13,13,12,11
    .byte 11,10,10,9,9,8,8,8,7,7,7,6,6,6,6,6
    .byte 6,6,6,6,6,6,7,7,7,8,8,8,9,9,10,10
    .byte 11,11,12,13,13,14,15,16,16,17,18,19,20,21,22,23
    .byte 24,25,26,28,29,30,31,32,34,35,36,37,39,40,41,43
    .byte 44,46,47,49,50,51,53,54,56,57,59,60,62,63,65,66
    .byte 68,70,71,73,74,76,77,79,80,82,83,85,86,87,89,90
    .byte 92,93,95,96,97,99,100,101,102,104,105,106,107,108,110,111
    .byte 112,113,114,115,116,117,118,119,120,120,121,122,123,123,124,125
    .byte 125,126,126,127,127,128,128,128,129,129,129,130,130,130,130,130
small:
    .byte 60,61,62,63,64,65,65,66,67,68,69,70,71,72,72,73
    .byte 74,75,76,77,77,78,79,80,81,81,82,83,83,84,85,86
    .byte 86,87,87,88,89,89,90,90,91,91,92,92,93,93,93,94
    .byte 94,95,95,95,95,96,96,96,96,96,97,97,97,97,97,97
    .byte 97,97,97,97,97,97,97,96,96,96,96,96,95,95,95,95
    .byte 94,94,93,93,93,92,92,91,91,90,90,89,89,88,87,87
    .byte 86,86,85,84,83,83,82,81,81,80,79,78,77,77,76,75
    .byte 74,73,72,72,71,70,69,68,67,66,65,65,64,63,62,61
    .byte 60,59,58,57,56,55,55,54,53,52,51,50,49,48,48,47
    .byte 46,45,44,43,43,42,41,40,39,39,38,37,37,36,35,34
    .byte 34,33,33,32,31,31,30,30,29,29,28,28,27,27,27,26
    .byte 26,25,25,25,25,24,24,24,24,24,23,23,23,23,23,23
    .byte 23,23,23,23,23,23,23,24,24,24,24,24,25,25,25,25
    .byte 26,26,27,27,27,28,28,29,29,30,30,31,31,32,33,33
    .byte 34,34,35,36,37,37,38,39,39,40,41,42,43,43,44,45
    .byte 46,47,48,48,49,50,51,52,53,54,55,55,56,57,58,59
    .byte 60,61,62,63,64,65,65,66,67,68,69,70,71,72,72,73
    .byte 74,75,76,77,77,78,79,80,81,81,82,83,83,84,85,86
    .byte 86,87,87,88,89,89,90,90,91,91,92,92,93,93,93,94
    .byte 94,95,95,95,95,96,96,96,96,96,97,97,97,97,97,97
