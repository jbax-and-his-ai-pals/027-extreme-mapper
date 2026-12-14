; MMCX Demo 1: Starflight 3D (60fps Flat-Shaded & Dithered 3D Space Combat)
; NES 2.0 Mapper 3841 (MMCX), Mode 1 (Gfx3D)

.include "../../common/mmcx.inc"
DEMO_MODE = 1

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
        lda #$07
        sta MMCX_AUD1_VOL

main_loop:
        jsr wait_nmi
        jsr read_pad1

        ; Trigger 2A03 SFX from coprocessor mailbox ($6010)
        lda MB_SFX
        beq @no_sfx
        sta tmp0
        lda #$00
        sta MB_SFX

        lda tmp0
        and #$01                ; laser
        beq @chk_boost
        lda #$9C
        ldx #$8B
        ldy #$40
        jsr sfx_pulse

@chk_boost:
        lda tmp0
        and #$08                ; boost
        beq @chk_exp
        lda #$8A
        ldx #$84
        ldy #$B0
        jsr sfx_pulse

@chk_exp:
        lda tmp0
        and #$04                ; explosion
        beq @chk_hit
        lda #$0E
        ldx #$0B
        jsr sfx_noise
        jmp @no_sfx

@chk_hit:
        lda tmp0
        and #$02                ; shield hit
        beq @no_sfx
        lda #$0F
        ldx #$0E
        jsr sfx_noise

@no_sfx:
        ; Step MMCX expansion synth sequencer every 7 frames
        inc mus_tick
        lda mus_tick
        cmp #7
        bcc main_loop
        lda #0
        sta mus_tick

        ldx mus_step
        lda bass_lo, x
        sta MMCX_AUD0_LO
        lda bass_hi, x
        sta MMCX_AUD0_HI

        lda arp_lo, x
        sta MMCX_AUD1_LO
        lda arp_hi, x
        sta MMCX_AUD1_HI

        lda drum_pat, x
        beq @next_step
        sta MMCX_AUD_PERC

@next_step:
        inx
        cpx #16
        bcc @save_step
        ldx #0
@save_step:
        stx mus_step
        jmp main_loop

.segment "RODATA"
palette_bg:
        .byte $0F, $01, $11, $21  ; Pal 0: Cyan/Blue (player ship, grid, HUD)
        .byte $0F, $06, $16, $27  ; Pal 1: Red/Orange (enemies, explosions)
        .byte $0F, $0A, $1A, $2A  ; Pal 2: Green/Teal (lasers, reticle)
        .byte $0F, $00, $10, $30  ; Pal 3: Gray/White (stars, asteroids)

; 16-step driving synthwave bass (Sawtooth, bit7=enable, bits4..5=0)
bass_lo:
        .byte $A8, $54, $A8, $54, $A8, $54, $8E, $8E
        .byte $7E, $3F, $7E, $3F, $70, $38, $7E, $8E
bass_hi:
        .byte $82, $81, $82, $81, $82, $81, $82, $82
        .byte $82, $81, $82, $81, $82, $81, $82, $82

; 16-step 25% pulse arpeggio (wave=1 -> bits4..5=$10, enable=$80 -> $90+hi)
arp_lo:
        .byte $54, $47, $38, $2A, $54, $47, $38, $2A
        .byte $3F, $35, $2A, $1F, $38, $2F, $25, $1C
arp_hi:
        .byte $91, $91, $91, $91, $91, $91, $91, $91
        .byte $91, $91, $91, $91, $91, $91, $91, $91

drum_pat:
        .byte 1, 3, 0, 3, 2, 3, 1, 3, 1, 3, 0, 3, 2, 3, 2, 3

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
