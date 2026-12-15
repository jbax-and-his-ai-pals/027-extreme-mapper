; MMCX Demo 7: Voxel Flight (Real-Time Voxel Terrain Flight)
; NES 2.0 Mapper 3841 (MMCX), Mode 7 (VoxelFlight)

.include "../../common/mmcx.inc"
DEMO_MODE = 7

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
        lda #$07
        sta MMCX_AUD1_VOL
        lda #$06
        sta MMCX_AUD2_VOL

main_loop:
        jsr wait_nmi
        jsr read_pad1

        lda MB_SFX
        beq @no_sfx
        sta tmp0
        lda #$00
        sta MB_SFX

        lda tmp0
        and #$01                ; ring chime
        beq @chk_boost
        lda #$9F
        ldx #$81
        ldy #$28
        jsr sfx_pulse

@chk_boost:
        lda tmp0
        and #$02                ; afterburner
        beq @chk_sw
        lda #$08
        ldx #$0B
        jsr sfx_noise

@chk_sw:
        lda tmp0
        and #$04                ; world switch
        beq @no_sfx
        lda #$8C
        ldx #$00
        ldy #$40
        jsr sfx_pulse

@no_sfx:
        inc mus_tick
        lda mus_tick
        cmp #8
        bcc main_loop
        lda #0
        sta mus_tick

        ldx mus_step
        lda v_bass_lo, x
        sta MMCX_AUD0_LO
        lda v_bass_hi, x
        sta MMCX_AUD0_HI

        lda v_lead_lo, x
        sta MMCX_AUD1_LO
        lda v_lead_hi, x
        sta MMCX_AUD1_HI

        lda v_chord_lo, x
        sta MMCX_AUD2_LO
        lda v_chord_hi, x
        sta MMCX_AUD2_HI

        lda v_drum, x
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
        .byte $0F, $01, $11, $21  ; Pal 0: Ocean / Sky / HUD
        .byte $0F, $07, $17, $27  ; Pal 1: Canyon / Mesa / Lava
        .byte $0F, $09, $19, $2A  ; Pal 2: Forest / Emerald Islands
        .byte $0F, $00, $10, $30  ; Pal 3: Mountain Peaks / Rings

v_bass_lo:
        .byte $A8, $A8, $00, $A8, $8E, $8E, $00, $8E
        .byte $7E, $7E, $00, $7E, $70, $70, $8E, $A8
v_bass_hi:
        .byte $A0, $A0, $20, $A0, $A0, $A0, $20, $A0
        .byte $A0, $A0, $20, $A0, $A0, $A0, $A0, $A0

v_lead_lo:
        .byte $3F, $35, $2A, $23, $2A, $35, $3F, $00
        .byte $38, $2F, $25, $1F, $25, $2F, $38, $2A
v_lead_hi:
        .byte $90, $90, $90, $90, $90, $90, $90, $10
        .byte $90, $90, $90, $90, $90, $90, $90, $90

v_chord_lo:
        .byte $54, $54, $54, $54, $47, $47, $47, $47
        .byte $3F, $3F, $3F, $3F, $38, $38, $47, $54
v_chord_hi:
        .byte $B0, $B0, $B0, $B0, $B0, $B0, $B0, $B0
        .byte $B0, $B0, $B0, $B0, $B0, $B0, $B0, $B0

v_drum:
        .byte 1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 3, 3, 2, 0, 3, 0

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
