; Rift Loop - steer through the break in each collapsing ring.
.include "../../common/direct.inc"
.segment "ZEROPAGE"
angle: .res 1
gap: .res 1
radius: .res 1
timer: .res 1
speed: .res 1
score: .res 1
life: .res 1
flash: .res 1
paused: .res 1
spin: .res 1
hit: .res 1
point: .res 2
.segment "CODE"
init:
    lda #0
    sta angle
    sta score
    sta flash
    sta timer
    sta paused
    lda #8
    sta gap
    lda #4
    sta speed
    lda #3
    sta life
    lda #24
    sta radius
loop:
    jsr read_pad1
    lda pad1_new
    and #$10
    beq :+
    lda life
    beq init
    lda paused
    eor #1
    sta paused
:
    lda life
    beq hold
    lda paused
    bne hold
    jsr update
hold:
    jsr render
    jsr show
    lda #0
    sta MMCX_AUD0_VOL
    lda flash
    beq loop
    dec flash
    lda flash
    sta MMCX_AUD0_VOL
    jmp loop

update:
    inc spin
    ldx #1
    bit pad1
    bpl :+
    inx
:
    lda pad1
    and #3
    beq @tick
    cmp #1
    bne @left
@right:
    inc angle
    dex
    bne @right
    beq @tick
@left:
    dec angle
    dex
    bne @left
@tick:
    inc timer
    lda timer
    cmp speed
    bcc @done
    lda #0
    sta timer
    dec radius
    lda radius
    cmp #12
    beq @check
    cmp #3
    bne @done
    lda #24
    sta radius
    lda gap
    asl
    asl
    sec
    adc gap
    adc #16
    and #63
    sta gap
    rts
@check:
    lda #10
    sta flash
    lda angle
    jsr distance
    bcc @pass
    inc hit
    dec life
    ldx #0
    jsr note
    lda #$0a
    ldx #$0d
    jmp sfx_noise
@pass:
    lda #0
    sta hit
    inc score
    lda score
    cmp #100
    bne :+
    lda #0
    sta score
:
    cmp #5
    bne :+
    dec speed
:
    cmp #12
    bne :+
    lda #2
    sta speed
:
    and #7
    tax
    jsr note
    lda #1
    sta MMCX_AUD_PERC
@done:
    rts

; Carry clear for the 13 safe positions, including across angle zero.
distance:
    sec
    sbc gap
    clc
    adc #6
    and #63
    cmp #13
    rts

; X = radius in 4px steps. Each row stores 64 x,y pairs.
circle:
    lda low,x
    sta point
    lda high,x
    sta point+1
    rts
plot:
    and #63
    asl
    tay
    lda (point),y
    sta px
    iny
    lda (point),y
    sta py
    rts

render:
    lda #0
    sta MMCX_CAN_CLEAR
    sta pal
    ldx #87
@stars:
    lda stars,x
    sta px
    lda stars+88,x
    sta py
    lda #1
    sta ink
    dex
    bpl @stars
    lda life
    beq track
    lda paused
    ora flash
    bne track
    ; Rotating six-arm spiral inside the orbit.
    ldx #7
@core:
    jsr circle
    txa
    asl
    asl
    clc
    adc spin
    sta tmp0
    lda #6
    sta tmp1
@arm:
    lda tmp0
    jsr plot
    lda #1
    sta ink
    lda #2
    sta ink
    lda #3
    sta ink
    lda tmp0
    clc
    adc #11
    sta tmp0
    dec tmp1
    bne @arm
    dex
    bne @core
track:
    ldx #12
    jsr circle
    ldx #63
@track:
    txa
    jsr plot
    lda #2
    sta ink
    dex
    bpl @track
    lda #1
    sta pal
    ldx radius
    jsr circle
    ldx #63
@wall:
    txa
    jsr distance
    bcc @skip
    txa
    jsr plot
    lda #1
    sta ink
    lda #3
    sta ink
    lda #2
    sta ink
    sta ink
@skip:
    dex
    bpl @wall
    lda #2
    sta pal
    lda angle
    jsr plot
    lda (point),y
    sec
    sbc #2
    sta tmp0
    dey
    ldx #0
@ship:
    lda tmp0
    sta py
    inc tmp0
    lda (point),y
    sec
    sbc offsets,x
    sta px
    lda #2
    sta ink
    lda #3
    sta ink
    sta ink
    cpx #0
    beq @tip
    cpx #4
    beq @tip
    sta ink
    sta ink
@tip:
    inx
    cpx #5
    bne @ship
    lda #3
    sta pal
    label_at 12,12,"RIFT LOOP"
    label_at 196,12,"GATES "
    lda score
    jsr number
    label_at 166,222,"HOLD A FOR SPEED"
    label_at 12,222,"HULL"
    ldx life
    beq lost
    lda #2
    sta pal
    stx tmp0
@heart:
    lda #'V'
    jsr glyph
    dec tmp0
    bne @heart
    lda paused
    beq live
    label_at 113,118,"PAUSED"
    rts
lost:
    label_at 106,112,"SIGNAL OUT"
    label_at 116,123,"START"
    rts
live:
    lda flash
    beq quiet
    lda hit
    bne damage
    label_at 118,117,"SYNC"
quiet:
    rts
damage:
    label_at 121,117,"HIT"
    rts
.segment "RODATA"
palette_bg:
    .byte $0f,$01,$11,$31, $0f,$06,$16,$27
    .byte $0f,$0b,$2b,$30, $0f,$02,$22,$30
offsets: .byte 0,1,1,1,0
stars:
.repeat 176,I
    .byte ((I*I*7+I*23+37) .mod 197)+22
.endrepeat
low:
.repeat 25,I
    .byte <(rings+I*128)
.endrepeat
high:
.repeat 25,I
    .byte >(rings+I*128)
.endrepeat
; Rounded polar coordinates (128,120) + 4*r*(cos(t),sin(t)), t = a*pi/32.
rings:
.include "rings.inc"
