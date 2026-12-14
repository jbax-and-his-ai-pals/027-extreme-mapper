; MMCX Demo 2: Colony Sim (Cellular Automata & Autonomous Colonists)
; NES 2.0 Mapper 3841 (MMCX), Mode 2 (ColonySim)

.include "../../common/mmcx.inc"
DEMO_MODE = 2

.segment "HEADER"
        .byte "NES", $1A
        .byte 2                 ; 32 KB PRG-ROM
        .byte 1                 ; 8 KB CHR-ROM
        .byte MMCX_HDR_FLAGS6
        .byte MMCX_HDR_FLAGS7
        .byte MMCX_HDR_BYTE8
        .byte 0, 0, 0, 0, 0, 0, 0

.include "../../common/boot.inc"

.segment "CODE"
reset_handler:
        ldx #$FF
        txs
        jsr nes_boot
        lda #$08
        sta MMCX_AUD0_VOL
        lda #$06
        sta MMCX_AUD1_VOL

main_loop:
        jsr wait_nmi
        jsr read_pad1

        lda MB_SFX
        beq @no_sfx
        sta tmp0
        lda #$00
        sta MB_SFX

        lda tmp0
        and #$04                ; ore deposited chime
        beq @chk_dig
        lda #$9A
        ldx #$00
        ldy #$30
        jsr sfx_pulse
        jmp @no_sfx

@chk_dig:
        lda tmp0
        and #$02                ; dig crunch
        beq @chk_tool
        lda #$07
        ldx #$09
        jsr sfx_noise
        jmp @no_sfx

@chk_tool:
        lda tmp0
        and #$01                ; tool click
        beq @no_sfx
        lda #$88
        ldx #$00
        ldy #$50
        jsr sfx_pulse

@no_sfx:
        ; Ambient organ/triangle colony loop every 12 frames
        inc mus_tick
        lda mus_tick
        cmp #12
        bcc main_loop
        lda #0
        sta mus_tick

        ldx mus_step
        lda pad_lo, x
        sta MMCX_AUD0_LO
        lda pad_hi, x
        sta MMCX_AUD0_HI
        lda chime_lo, x
        sta MMCX_AUD1_LO
        lda chime_hi, x
        sta MMCX_AUD1_HI

        inx
        cpx #16
        bcc @save
        ldx #0
@save:  stx mus_step
        jmp main_loop

.segment "RODATA"
palette_bg:
        .byte $0F, $08, $17, $30  ; Pal 0: Earth/Dirt/Wall/HUD
        .byte $0F, $06, $27, $37  ; Pal 1: Lava/Ore/Gold
        .byte $0F, $0C, $1C, $2A  ; Pal 2: Water/Moss/Colonists
        .byte $0F, $00, $28, $30  ; Pal 3: Rock/Sand/Stockpile

; Triangle (wave=2 -> $A0+hi) gentle bass
pad_lo:
        .byte $C0, $C0, $98, $98, $80, $80, $98, $98
        .byte $B0, $B0, $88, $88, $70, $70, $88, $98
pad_hi:
        .byte $A2, $A2, $A2, $A2, $A2, $A2, $A2, $A2
        .byte $A2, $A2, $A2, $A2, $A2, $A2, $A2, $A2

; Organ (wave=3 -> $B0+hi) sparse melody
chime_lo:
        .byte $60, $00, $4C, $00, $40, $00, $38, $00
        .byte $58, $00, $44, $00, $38, $00, $44, $00
chime_hi:
        .byte $B1, $31, $B1, $31, $B1, $31, $B1, $31
        .byte $B1, $31, $B1, $31, $B1, $31, $B1, $31

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
