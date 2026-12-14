; MMCX Demo 3: Seamless Multi-Biome Open World ("WorldStream")
; NES 2.0 Mapper 3841 (MMCX), Mode 3 (WorldStream)

.include "../../common/mmcx.inc"
DEMO_MODE = 3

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
        lda #$09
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
        and #$04                ; astral sonar pulse
        beq @chk_step
        lda #$9C
        ldx #$82
        ldy #$35
        jsr sfx_pulse
        jmp @no_sfx

@chk_step:
        lda tmp0
        and #$01                ; footstep
        beq @no_sfx
        lda #$04
        ldx #$0C
        jsr sfx_noise

@no_sfx:
        ; Adaptive per-biome MMCX expansion audio every 9 frames
        inc mus_tick
        lda mus_tick
        cmp #9
        bcc main_loop
        lda #0
        sta mus_tick

        ; Offset table by biome (0..4) * 8 steps
        lda MB_STAT1            ; current biome 0..4
        and #$03
        asl a
        asl a
        asl a
        sta tmp0
        lda mus_step
        and #$07
        clc
        adc tmp0
        tax

        lda w_bass_lo, x
        sta MMCX_AUD0_LO
        lda w_bass_hi, x
        sta MMCX_AUD0_HI
        lda w_lead_lo, x
        sta MMCX_AUD1_LO
        lda w_lead_hi, x
        sta MMCX_AUD1_HI

        inc mus_step
        jmp main_loop

.segment "RODATA"
palette_bg:
        .byte $0F, $09, $11, $30  ; Pal 0: Coast/Citadel/Hero
        .byte $0F, $07, $16, $27  ; Pal 1: Canyon/Magma
        .byte $0F, $01, $21, $2C  ; Pal 2: Water/Crystal/Sonar
        .byte $0F, $00, $10, $20  ; Pal 3: Stone/Basalt

; 4 biome motifs x 8 steps (Triangle / Saw / Organ / Pulse)
w_bass_lo:
        .byte $B0,$B0,$98,$98,$80,$80,$98,$A8  ; Coast
        .byte $C8,$A8,$C8,$98,$B8,$98,$88,$A8  ; Canyon
        .byte $70,$70,$60,$60,$54,$54,$60,$70  ; Crystal
        .byte $D8,$D8,$C0,$C0,$B0,$B0,$A0,$C0  ; Magma/Citadel
w_bass_hi:
        .byte $A2,$A2,$A2,$A2,$A2,$A2,$A2,$A2
        .byte $82,$82,$82,$82,$82,$82,$82,$82
        .byte $B2,$B2,$B2,$B2,$B2,$B2,$B2,$B2
        .byte $92,$92,$92,$92,$92,$92,$92,$92

w_lead_lo:
        .byte $58,$4C,$40,$4C,$58,$40,$38,$40
        .byte $64,$54,$48,$54,$64,$48,$40,$48
        .byte $38,$30,$2A,$24,$30,$2A,$24,$1E
        .byte $6C,$60,$54,$60,$6C,$54,$48,$54
w_lead_hi:
        .byte $B1,$B1,$B1,$B1,$B1,$B1,$B1,$B1
        .byte $91,$91,$91,$91,$91,$91,$91,$91
        .byte $A1,$A1,$A1,$A1,$A1,$A1,$A1,$A1
        .byte $81,$81,$81,$81,$81,$81,$81,$81

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
