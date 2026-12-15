; MMCX Demo 9: Galaxy Forge (Colliding-Galaxy N-Body Sandbox)
; NES 2.0 Mapper 3841 (MMCX), Mode 9 (GalaxyForge)
; The kernel composes its own ambient score through the mailbox audio bridge (bridge.inc).

.include "../../common/mmcx.inc"
DEMO_MODE = 9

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
        .byte $0F, $02, $21, $30  ; Pal 0: Galaxy A (blue / sky / white)
        .byte $0F, $06, $27, $37  ; Pal 1: Galaxy B (crimson / orange / pale gold)
        .byte $0F, $04, $24, $30  ; Pal 2: Tidal mix & galaxy C (violet / pink / white)
        .byte $0F, $00, $10, $30  ; Pal 3: Deep field & HUD (gray / white)

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
