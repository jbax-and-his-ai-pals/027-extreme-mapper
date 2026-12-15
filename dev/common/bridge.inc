; Shared 6502 shell for kernels that compose their own music (MmcxMusic.h).
; Include after boot.inc. Each frame it:
;   - reads joypad 1 into the mailbox
;   - copies the mailbox audio bridge ($6020-$602D) into MMCX expansion audio ($5020-$502D)
;   - turns MB_SFX bits into hardware hits:
;       bit0 = retrigger MMCX percussion from MB_AUD_PERC
;       bit1 = high 2A03 pulse blip      bit2 = 2A03 noise burst
;       bit3 = low 2A03 pulse thud       bit4 = rising 2A03 chirp

.segment "CODE"
reset_handler:
        ldx #$FF
        txs
        jsr nes_boot

bridge_loop:
        jsr wait_nmi
        jsr read_pad1

        ldx #0
@copy:  lda $6020, x                ; AUDn_LO, AUDn_HI, AUDn_VOL (skip pad byte)
        sta $5020, x
        lda $6021, x
        sta $5021, x
        lda $6022, x
        sta $5022, x
        inx
        inx
        inx
        inx
        cpx #12
        bcc @copy
        lda MB_AUD_PVOL
        sta MMCX_AUD_PVOL

        lda MB_SFX
        beq bridge_loop
        sta tmp0
        lda #$00
        sta MB_SFX

        lsr tmp0                    ; bit0: percussion
        bcc @b1
        lda MB_AUD_PERC
        sta MMCX_AUD_PERC
@b1:    lsr tmp0                    ; bit1: high blip
        bcc @b2
        lda #$86
        ldx #$00
        ldy #$30
        jsr sfx_pulse
@b2:    lsr tmp0                    ; bit2: noise burst
        bcc @b3
        lda #$05
        ldx #$0B
        jsr sfx_noise
@b3:    lsr tmp0                    ; bit3: low thud
        bcc @b4
        lda #$8F
        sta APU_PL1_VOL
        lda #$00
        sta APU_PL1_SWP
        lda #$80
        sta APU_PL1_LO
        lda #$1A
        sta APU_PL1_HI
@b4:    lsr tmp0                    ; bit4: rising chirp (sweep up)
        bcc @done
        lda #$84
        ldx #$BA
        ldy #$A0
        jsr sfx_pulse
@done:  jmp bridge_loop
