; MMCX Demo 6: Fractal Scope (Interactive Fractal & Demoscene Explorer)
; NES 2.0 Mapper 3841 (MMCX), Mode 6 (FractalScope)

.include "../../common/mmcx.inc"
DEMO_MODE = 6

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
        lda #$0A
        sta MMCX_AUD0_VOL
        lda #$07
        sta MMCX_AUD1_VOL
        lda #$08
        sta MMCX_AUD2_VOL

main_loop:
        jsr wait_nmi
        jsr read_pad1

        lda MB_SFX
        beq @no_sfx
        sta tmp0
        lda #$00
        sta MB_SFX
        lda #$9A
        ldx #$00
        ldy #$38
        jsr sfx_pulse

@no_sfx:
        inc mus_tick
        lda mus_tick
        cmp #7
        bcc main_loop
        lda #0
        sta mus_tick

        ldx mus_step
        lda d_bass_lo, x
        sta MMCX_AUD0_LO
        sta MB_IN0
        lda d_bass_hi, x
        sta MMCX_AUD0_HI

        lda d_lead_lo, x
        sta MMCX_AUD1_LO
        sta MB_IN1
        lda d_lead_hi, x
        sta MMCX_AUD1_HI

        lda d_arp_lo, x
        sta MMCX_AUD2_LO
        sta MB_IN2
        lda d_arp_hi, x
        sta MMCX_AUD2_HI

        lda d_drum, x
        beq @next
        sta MMCX_AUD_PERC
        sta MB_IN3

@next:
        inx
        cpx #16
        bcc @save
        ldx #0
@save:  stx mus_step
        jmp main_loop

.segment "RODATA"
palette_bg:
        .byte $0F, $02, $11, $31  ; Pal 0: Deep Blue / Cyan / Ice
        .byte $0F, $05, $16, $27  ; Pal 1: Magenta / Crimson / Gold
        .byte $0F, $0A, $1A, $3A  ; Pal 2: Emerald / Mint / Bright Green
        .byte $0F, $04, $14, $30  ; Pal 3: Violet / Orchid / White

d_bass_lo:
        .byte $9F, $9F, $4F, $9F, $7E, $7E, $3F, $7E
        .byte $8E, $8E, $47, $8E, $70, $70, $38, $7E
d_bass_hi:
        .byte $80, $80, $80, $80, $80, $80, $80, $80
        .byte $80, $80, $80, $80, $80, $80, $80, $80

d_lead_lo:
        .byte $35, $2A, $23, $1F, $2A, $23, $1C, $1F
        .byte $2F, $23, $1F, $1A, $23, $1F, $17, $1F
d_lead_hi:
        .byte $B0, $B0, $B0, $B0, $B0, $B0, $B0, $B0
        .byte $B0, $B0, $B0, $B0, $B0, $B0, $B0, $B0

d_arp_lo:
        .byte $4F, $3F, $35, $27, $4F, $3F, $35, $27
        .byte $47, $38, $2F, $23, $38, $2F, $23, $1C
d_arp_hi:
        .byte $90, $90, $90, $90, $90, $90, $90, $90
        .byte $90, $90, $90, $90, $90, $90, $90, $90

d_drum:
        .byte 1, 3, 0, 3, 2, 3, 1, 3, 1, 3, 0, 3, 2, 3, 2, 3

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
