; MMCX Demo 11: Murmuration (Starling Flock Boids)
; NES 2.0 Mapper 3841 (MMCX), Mode 11 (Murmuration)
; The kernel composes its own waltz through the mailbox audio bridge (bridge.inc).

.include "../../common/mmcx.inc"
DEMO_MODE = 11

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
        ; One continuous 9-step sunset ramp; neighbouring palettes share their edge color
        .byte $0F, $01, $02, $13  ; Pal 0: Upper sky (navy / indigo / purple)
        .byte $0F, $13, $14, $24  ; Pal 1: Mid sky (purple / magenta / pink)
        .byte $0F, $24, $26, $27  ; Pal 2: Low sky (pink / salmon / orange)
        .byte $0F, $27, $28, $38  ; Pal 3: Horizon, sun & HUD (orange / gold / pale yellow)

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
