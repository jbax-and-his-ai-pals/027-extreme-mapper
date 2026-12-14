; Shared 6502 boot, joypad, 2A03 SFX, and MMCX expansion music sequencer

.segment "ZEROPAGE"
pad1:       .res 1
pad1_old:   .res 1
pad1_new:   .res 1
nmi_flag:   .res 1
mus_tick:   .res 1
mus_step:   .res 1
tmp0:       .res 1
tmp1:       .res 1

.segment "CODE"

; Standard NES reset & PPU init; expects `palette_bg` (16 bytes) and `DEMO_MODE`
nes_boot:
        sei
        cld
        ldx #$40
        stx $4017               ; disable APU frame IRQ
        ldx #$00
        stx PPUCTRL
        stx PPUMASK
        stx $4010               ; disable DMC IRQ

@vb1:   bit PPUSTATUS
        bpl @vb1

        txa
@clr:   sta $0000, x
        sta $0300, x
        sta $0400, x
        sta $0500, x
        sta $0600, x
        sta $0700, x
        lda #$FF
        sta $0200, x            ; hide OAM sprites
        lda #$00
        inx
        bne @clr

@vb2:   bit PPUSTATUS
        bpl @vb2

        ; Load 4 BG palettes ($3F00-$3F0F)
        bit PPUSTATUS
        lda #$3F
        sta PPUADDR
        lda #$00
        sta PPUADDR
        ldx #0
@pal:   lda palette_bg, x
        sta PPUDATA
        inx
        cpx #16
        bcc @pal

        ; Clear nametable $2000-$23FF
        lda #$20
        sta PPUADDR
        lda #$00
        sta PPUADDR
        ldy #4
        ldx #0
@nt:    sta PPUDATA
        inx
        bne @nt
        dey
        bne @nt

        ; Enable 2A03 Pulse 1 + Noise
        lda #$09
        sta APU_STATUS

        ; Enable MMCX Expansion Audio master
        lda #$C1                ; vol=12, enable=1
        sta MMCX_AUD_MASTER
        lda #$0C
        sta MMCX_AUD_PVOL

        ; Select MMCX Coprocessor Mode & enable canvas + auto-tick
        lda #DEMO_MODE
        sta MMCX_MODE
        lda #$01
        sta MMCX_CMD            ; render initial frame
        lda #$05                ; CANVAS_EN | AUTO_TICK
        sta MMCX_CTRL

        ; Reset scroll & enable BG rendering + NMI
        bit PPUSTATUS
        lda #$00
        sta PPUSCROLL
        sta PPUSCROLL
        sta OAMADDR
        lda #$02
        sta OAMDMA
        lda #$80                ; NMI on
        sta PPUCTRL
        lda #$0A                ; show BG + left 8px BG
        sta PPUMASK
        rts

; Read Joypad 1 and push to MMCX mailbox ($6000-$6001)
read_pad1:
        lda pad1
        sta pad1_old
        lda #$01
        sta JOY1
        lda #$00
        sta JOY1
        ldx #8
@loop:  lda JOY1
        lsr a
        rol pad1
        dex
        bne @loop
        lda pad1
        eor pad1_old
        and pad1
        sta pad1_new
        lda pad1
        sta MB_PAD1
        lda pad1_new
        sta MB_PAD1_NEW
        rts

; Fire 2A03 Pulse 1 SFX: A = vol/duty, X = sweep, Y = period lo (hi=$18)
sfx_pulse:
        sta APU_PL1_VOL
        stx APU_PL1_SWP
        sty APU_PL1_LO
        lda #$18
        sta APU_PL1_HI
        rts

; Fire 2A03 Noise SFX: A = vol, X = period
sfx_noise:
        sta APU_NOISE_V
        stx APU_NOISE_P
        lda #$28
        sta APU_NOISE_L
        rts

; Wait for NMI
wait_nmi:
        lda #0
        sta nmi_flag
@wait:  lda nmi_flag
        beq @wait
        rts

nmi_handler:
        inc nmi_flag
        rti

irq_handler:
        rti
