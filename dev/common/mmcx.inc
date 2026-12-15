; MMCX Hardware Definitions (NES 2.0 Mapper 3841 = $0F01)

MMCX_MAPPER     = 3841
MMCX_HDR_FLAGS6 = $11   ; mapper low nibble = 1, vertical mirroring
MMCX_HDR_FLAGS7 = $08   ; NES 2.0 signature, mapper mid nibble = 0
MMCX_HDR_BYTE8  = $0F   ; mapper high nibble = $0F -> $0F01 = 3841

; Control & Status Registers ($5000-$503F)
MMCX_CTRL       = $5000 ; bit0: CANVAS_EN, bit1: SWAP_REQ, bit2: AUTO_TICK, bit7: IRQ_EN
MMCX_STATUS     = $5001 ; bit0: IRQ, bit6: IN_FRAME, bit7: VBLANK
MMCX_MODE       = $5002 ; 0=Raw, 1=Gfx3D, 2=ColonySim, 3=WorldStream, 4=Crypt3D, 5=TurboOutrun, 6=FractalScope, 7=VoxelFlight, 8=SynthStudio,
                        ; 9=GalaxyForge, 10=NeonPinball, 11=Murmuration, 12=ClothLab
MMCX_CMD        = $5003 ; 1=Step+Swap, 2=Reset kernel
MMCX_IRQ_LINE   = $5004
MMCX_PRG0       = $5005
MMCX_PRG1       = $5006
MMCX_PRG2       = $5007
MMCX_CHR        = $5008
MMCX_ID         = $500F ; reads $58 ('X')

; Direct Canvas Ports (Mode 0)
MMCX_CAN_X      = $5010
MMCX_CAN_Y      = $5011
MMCX_CAN_ATTR   = $5012
MMCX_CAN_PIXEL  = $5013
MMCX_CAN_CLEAR  = $5014

; Expansion Audio Synth ($5020-$502F)
MMCX_AUD0_LO    = $5020
MMCX_AUD0_HI    = $5021
MMCX_AUD0_VOL   = $5022
MMCX_AUD1_LO    = $5024
MMCX_AUD1_HI    = $5025
MMCX_AUD1_VOL   = $5026
MMCX_AUD2_LO    = $5028
MMCX_AUD2_HI    = $5029
MMCX_AUD2_VOL   = $502A
MMCX_AUD_PERC   = $502C ; 1=kick, 2=snare, 3=hihat
MMCX_AUD_PVOL   = $502D
MMCX_AUD_MASTER = $502F ; bit0=enable, bits4..7=global vol

; Coprocessor Mailbox ($6000-$603F)
MB_PAD1         = $6000
MB_PAD1_NEW     = $6001
MB_FRAME_LO     = $6002
MB_FRAME_HI     = $6003
MB_SFX          = $6010
MB_STAT1        = $6011
MB_STAT2        = $6012
MB_STAT3        = $6013

; Kernel-specific inputs & audio bridge
MB_IN0          = $6004
MB_IN1          = $6005
MB_IN2          = $6006
MB_IN3          = $6007
MB_AUD0_LO      = $6020
MB_AUD0_HI      = $6021
MB_AUD0_VOL     = $6022
MB_AUD1_LO      = $6024
MB_AUD1_HI      = $6025
MB_AUD1_VOL     = $6026
MB_AUD2_LO      = $6028
MB_AUD2_HI      = $6029
MB_AUD2_VOL     = $602A
MB_AUD_PERC     = $602C
MB_AUD_PVOL     = $602D

; NES PPU / APU / Joypad
PPUCTRL   = $2000
PPUMASK   = $2001
PPUSTATUS = $2002
OAMADDR   = $2003
PPUSCROLL = $2005
PPUADDR   = $2006
PPUDATA   = $2007
OAMDMA    = $4014

APU_PL1_VOL  = $4000
APU_PL1_SWP  = $4001
APU_PL1_LO   = $4002
APU_PL1_HI   = $4003
APU_NOISE_V  = $400C
APU_NOISE_P  = $400E
APU_NOISE_L  = $400F
APU_STATUS   = $4015
JOY1         = $4016
