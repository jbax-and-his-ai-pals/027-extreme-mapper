; MMCX Demo 10: Neon Pinball (Sub-stepped Physics Pinball Table)
; NES 2.0 Mapper 3841 (MMCX), Mode 10 (NeonPinball)
; The kernel composes its own score and bumper stings through the mailbox audio bridge (bridge.inc).

.include "../../common/mmcx.inc"
DEMO_MODE = 10

.segment "HEADER"
        .byte "NES", $1A
        .byte 2                 ; 32 KB PRG-ROM
        .byte 1                 ; 8 KB CHR-ROM
        .byte MMCX_HDR_FLAGS6
        .byte MMCX_HDR_FLAGS7
        .byte MMCX_HDR_BYTE8
        .byte 0, 0, 0, 0, 0, 0, 0

.include "../../common/boot.inc"
.include "../../common/bridge.inc"

.segment "RODATA"
palette_bg:
        .byte $0F, $01, $21, $30  ; Pal 0: Playfield & rails (navy / sky blue / white)
        .byte $0F, $06, $27, $30  ; Pal 1: Bumpers & slingshots (crimson / orange / white)
        .byte $0F, $0A, $2A, $30  ; Pal 2: Targets, lanes, saucer (forest / lime / white)
        .byte $0F, $01, $28, $30  ; Pal 3: Flippers & HUD (navy / gold / white)

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
