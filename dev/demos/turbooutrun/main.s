; MMCX Demo 5: Turbo Outrun (Mode-7 / Super Scaler Arcade Racer)
; NES 2.0 Mapper 3841 (MMCX), Mode 5 (TurboOutrun)

.include "../../common/mmcx.inc"
DEMO_MODE = 5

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
        lda #$0B
        sta MMCX_AUD0_VOL
        lda #$08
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
        and #$01                ; turbo boost
        beq @chk_over
        lda #$8A
        ldx #$84
        ldy #$A0
        jsr sfx_pulse

@chk_over:
        lda tmp0
        and #$02                ; overtake chime
        beq @chk_bump
        lda #$9C
        ldx #$00
        ldy #$30
        jsr sfx_pulse

@chk_bump:
        lda tmp0
        and #$04                ; bump
        beq @chk_lap
        lda #$0E
        ldx #$0D
        jsr sfx_noise

@chk_lap:
        lda tmp0
        and #$08                ; lap fanfare
        beq @no_sfx
        lda #$9F
        ldx #$81
        ldy #$24
        jsr sfx_pulse

@no_sfx:
        inc mus_tick
        lda mus_tick
        cmp #6
        bcc main_loop
        lda #0
        sta mus_tick

        ldx mus_step
        lda out_bass_lo, x
        sta MMCX_AUD0_LO
        lda out_bass_hi, x
        sta MMCX_AUD0_HI

        lda out_lead_lo, x
        sta MMCX_AUD1_LO
        lda out_lead_hi, x
        sta MMCX_AUD1_HI

        lda out_drum, x
        beq @next
        sta MMCX_AUD_PERC

@next:
        inx
        cpx #16
        bcc @save
        ldx #0
@save:  stx mus_step
        jmp main_loop

.segment "RODATA"
palette_bg:
        .byte $0F, $02, $12, $21  ; Pal 0: Sky / Horizon / Car Accents
        .byte $0F, $06, $16, $27  ; Pal 1: Synth Sun / Curbs / Boost / Rivals
        .byte $0F, $09, $19, $2A  ; Pal 2: Coastal Grass / Palms
        .byte $0F, $00, $10, $30  ; Pal 3: Asphalt / Lane Stripes / HUD

; Driving OutRun synthwave bass (Sawtooth: wave=0 -> $80+hi)
out_bass_lo:
        .byte $A8, $54, $A8, $54, $A8, $54, $A8, $54
        .byte $7E, $3F, $7E, $3F, $8E, $47, $8E, $47
out_bass_hi:
        .byte $80, $80, $80, $80, $80, $80, $80, $80
        .byte $80, $80, $80, $80, $80, $80, $80, $80

; 25% pulse melody lead (wave=1 -> $90+hi)
out_lead_lo:
        .byte $35, $2A, $23, $2A, $35, $2A, $1F, $23
        .byte $2A, $23, $1C, $23, $2F, $2A, $23, $2A
out_lead_hi:
        .byte $90, $90, $90, $90, $90, $90, $90, $90
        .byte $90, $90, $90, $90, $90, $90, $90, $90

out_drum:
        .byte 1, 3, 3, 3, 2, 3, 1, 3, 1, 3, 3, 3, 2, 3, 2, 3

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
