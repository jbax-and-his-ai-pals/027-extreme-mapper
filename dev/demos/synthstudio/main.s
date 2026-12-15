; MMCX Demo 8: Synth Studio (4-Track Interactive Expansion Synth Tracker)
; NES 2.0 Mapper 3841 (MMCX), Mode 8 (SynthStudio)

.include "../../common/mmcx.inc"
DEMO_MODE = 8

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

main_loop:
        jsr wait_nmi
        jsr read_pad1

        ; Copy live 4-channel synth state from mailbox ($6020-$602D) to MMCX audio ($5020-$502D)
        lda MB_AUD0_LO
        sta MMCX_AUD0_LO
        lda MB_AUD0_HI
        sta MMCX_AUD0_HI
        lda MB_AUD0_VOL
        sta MMCX_AUD0_VOL

        lda MB_AUD1_LO
        sta MMCX_AUD1_LO
        lda MB_AUD1_HI
        sta MMCX_AUD1_HI
        lda MB_AUD1_VOL
        sta MMCX_AUD1_VOL

        lda MB_AUD2_LO
        sta MMCX_AUD2_LO
        lda MB_AUD2_HI
        sta MMCX_AUD2_HI
        lda MB_AUD2_VOL
        sta MMCX_AUD2_VOL

        lda MB_AUD_PVOL
        sta MMCX_AUD_PVOL

        lda MB_SFX
        beq main_loop
        sta tmp0
        lda #$00
        sta MB_SFX

        lda tmp0
        and #$01                ; fresh drum trigger
        beq @chk_ui
        lda MB_AUD_PERC
        sta MMCX_AUD_PERC
        inc mus_step

@chk_ui:
        lda tmp0
        and #$02                ; UI click SFX
        beq main_loop
        lda #$86
        ldx #$00
        ldy #$30
        jsr sfx_pulse
        jmp main_loop

.segment "RODATA"
palette_bg:
        .byte $0F, $01, $11, $31  ; Pal 0: Track 0 (Cyan)
        .byte $0F, $06, $16, $27  ; Pal 1: Track 1 (Amber/Red)
        .byte $0F, $0A, $1A, $2A  ; Pal 2: Track 2 (Green)
        .byte $0F, $00, $28, $30  ; Pal 3: Track 3 / HUD (Gold/Silver)

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
