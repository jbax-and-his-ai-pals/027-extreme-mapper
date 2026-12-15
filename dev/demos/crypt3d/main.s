; MMCX Demo 4: Crypt 3D (60fps First-Person Dungeon Raycaster)
; NES 2.0 Mapper 3841 (MMCX), Mode 4 (Crypt3D)

.include "../../common/mmcx.inc"
DEMO_MODE = 4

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

main_loop:
        jsr wait_nmi
        jsr read_pad1

        lda MB_SFX
        beq @no_sfx
        sta tmp0
        lda #$00
        sta MB_SFX

        lda tmp0
        and #$01                ; blaster
        beq @chk_kill
        lda #$9C
        ldx #$8B
        ldy #$3C
        jsr sfx_pulse

@chk_kill:
        lda tmp0
        and #$02                ; wraith kill
        beq @chk_gem
        lda #$0E
        ldx #$0B
        jsr sfx_noise

@chk_gem:
        lda tmp0
        and #$04                ; gem pickup
        beq @chk_hurt
        lda #$9E
        ldx #$00
        ldy #$28
        jsr sfx_pulse

@chk_hurt:
        lda tmp0
        and #$08                ; hurt
        beq @no_sfx
        lda #$0F
        ldx #$0F
        jsr sfx_noise

@no_sfx:
        inc mus_tick
        lda mus_tick
        cmp #10
        bcc main_loop
        lda #0
        sta mus_tick

        ldx mus_step
        lda dng_bass_lo, x
        sta MMCX_AUD0_LO
        lda dng_bass_hi, x
        sta MMCX_AUD0_HI

        lda dng_org_lo, x
        sta MMCX_AUD1_LO
        lda dng_org_hi, x
        sta MMCX_AUD1_HI

        lda dng_drum, x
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
        .byte $0F, $01, $11, $31  ; Pal 0: Crystal / Plasma
        .byte $0F, $06, $16, $27  ; Pal 1: Crimson Temple / Wraiths / Fire
        .byte $0F, $09, $1A, $2A  ; Pal 2: Mossy Pillars / Gems / Minimap
        .byte $0F, $00, $10, $30  ; Pal 3: Stone Bricks / HUD

; Dark D-minor dungeon bass (Triangle: wave=2 -> $A0+hi)
dng_bass_lo:
        .byte $BD, $BD, $00, $BD, $9F, $9F, $00, $A8
        .byte $E1, $E1, $00, $E1, $C9, $00, $A8, $9F
dng_bass_hi:
        .byte $A0, $A0, $20, $A0, $A0, $A0, $20, $A0
        .byte $A0, $A0, $20, $A0, $A0, $20, $A0, $A0

; Gothic organ lead (Organ: wave=3 -> $B0+hi)
dng_org_lo:
        .byte $5E, $00, $4F, $47, $00, $3F, $47, $00
        .byte $5E, $00, $54, $4F, $00, $47, $3F, $4F
dng_org_hi:
        .byte $B0, $30, $B0, $B0, $30, $B0, $B0, $30
        .byte $B0, $30, $B0, $B0, $30, $B0, $B0, $B0

dng_drum:
        .byte 1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 1, 0, 2, 0, 3, 2

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
