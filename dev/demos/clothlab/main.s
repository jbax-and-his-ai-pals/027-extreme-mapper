; MMCX Demo 12: Cloth Lab (Tearable 3D Verlet Cloth)
; NES 2.0 Mapper 3841 (MMCX), Mode 12 (ClothLab)
; The kernel composes its own chamber loop through the mailbox audio bridge (bridge.inc).

.include "../../common/mmcx.inc"
DEMO_MODE = 12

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
        .byte $0F, $01, $11, $1C  ; Pal 0: Room (navy / slate / steel teal)
        .byte $0F, $06, $16, $26  ; Pal 1: Cloth front (maroon / crimson / rose)
        .byte $0F, $08, $28, $38  ; Pal 2: Cloth back (olive / gold / cream)
        .byte $0F, $00, $10, $30  ; Pal 3: Props, cursor & HUD (gray / silver / white)

.segment "VECTORS"
        .word nmi_handler
        .word reset_handler
        .word irq_handler
