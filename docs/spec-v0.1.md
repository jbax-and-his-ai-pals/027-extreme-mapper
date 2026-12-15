# MMCX — Extreme PPU-Coherent Coprocessor Mapper (NES 2.0 Mapper 3841)

**Core Philosophy:** *"Authentic NES, Unlimited Backend."*
Every pixel on screen passes through the stock 256×240 NES PPU pipeline, obeying the 54-color master palette, 4 background palettes (3 colors + universal BG per 8×1 sliver), hardware OAM sprites, and authentic scanline timing. The cartridge never bypasses the PPU or touches PPU internals.

## 1. The 72-Pin Connector Rule

Enforced at build time by `dev/tools/check-connector.py`:
- The mapper may only observe CPU/PPU bus signals (`ReadRegister`, `WriteRegister`, `MapperReadVram`, `ProcessCpuClock`, `ReadRam`/`WriteRam` snooping on `$2000–$3FFF`).
- `GetPpu()` may only be called to forward `ReadRam`/`WriteRam`/`PeekRam`.
- `GetCpu()` may only be called to assert/clear `IRQSource::External` (`/IRQ` pin).
- Cartridge audio is mixed via `BaseExpansionAudio` (`AddExpansionAudioDelta`), modeling the cartridge expansion audio pin.

## 2. Memory Map

| Address Range | Size | Description |
|---|---|---|
| `$5000–$503F` | 64 B | MMCX Control, Coprocessor, IRQ, and Audio registers |
| `$6000–$7FFF` | 8 KB | **Coprocessor Mailbox & Shared RAM** (`$6000–$60FF` command/telemetry, `$6100–$7FFF` shared scratch/PRG-RAM) |
| `$8000–$9FFF` | 8 KB | Switchable PRG-ROM Bank 0 |
| `$A000–$BFFF` | 8 KB | Switchable PRG-ROM Bank 1 |
| `$C000–$DFFF` | 8 KB | Switchable PRG-ROM Bank 2 |
| `$E000–$FFFF` | 8 KB | Fixed PRG-ROM (last 8 KB bank) |

## 3. PPU-Coherent 8×1 Sliver Canvas

When `MMCX_CTRL` bit 0 (`CANVAS_EN`) is set, the cartridge overrides background attribute and pattern fetches during active rendering (`line 0..239`, `col 0..31`):
- **Front / Back Buffers:** Each buffer holds `240 × 32` slivers (`chrLo[240][32]`, `chrHigh[240][32]`, `attr[240][32]`).
- **Per-Sliver Palette:** `attr[y][x]` (0..3) is expanded to `attr * 0x55` on the PPU attribute fetch, giving every **8×1 pixel sliver** its own choice of the 4 PPU background palettes (`$3F00–$3F0F`).
- **Zero-Tear V-Blank Swap:** Writing `SWAP_REQ` (`$5000` bit 1) or triggering a coprocessor frame-step queues a front/back buffer swap on the next inferred V-blank (PPU bus idle + NMI vector fetch).

## 4. Register Map (`$5000–$503F`)

### Core & Banking
- `$5000` (`MMCX_CTRL`, R/W):
  - Bit 0: `CANVAS_EN` (1 = serve 8×1 sliver canvas on BG fetches)
  - Bit 1: `SWAP_REQ` (write 1 to request V-blank buffer swap; clears on swap)
  - Bit 2: `AUTO_TICK` (1 = automatically step active coprocessor kernel once per V-blank)
  - Bit 7: `IRQ_EN` (1 = enable scanline IRQ)
- `$5001` (`MMCX_STATUS`, R):
  - Bit 0: `IRQ_PENDING` (reading clears IRQ)
  - Bit 6: `IN_FRAME`
  - Bit 7: `VBLANK` (set on V-blank, cleared on read)
- `$5002` (`MMCX_MODE`, R/W): Coprocessor kernel select:
  - `0`: Raw / Direct Canvas (6502 draws via `$5010–$5015` pixel/clear ports)
  - `1`: **Gfx3D** — 60fps 3D flat-shaded & Bayer-dithered polygon/starfield rasterizer
  - `2`: **ColonySim** — 60Hz cellular automata (water/lava/sand) + autonomous colonists
  - `3`: **WorldStream** — Seamless multi-biome world streamer (virtual multi-GB address space)
  - `4`: **Crypt3D** — 60fps DDA first-person dungeon raycaster with textured walls, fog, enemies, and minimap
  - `5`: **TurboOutrun** — Mode-7 / Super Scaler pseudo-3D arcade racer with parallax sky, hills, curves, and rivals
  - `6`: **FractalScope** — Real-time Mandelbrot/Julia/Plasma/Tunnel demoscene explorer with audio visualizer
  - `7`: **VoxelFlight** — Real-time Comanche-style voxel terrain flight with checkpoint rings
  - `8`: **SynthStudio** — 4-track × 16-step interactive MMCX expansion synth tracker with live oscilloscopes
  - `9`: **GalaxyForge** — 4096-star colliding-galaxy n-body sandbox (merger, flyby, ring, triple) with orbit camera
  - `10`: **NeonPinball** — 8-substep physics pinball table: flippers, pop bumpers, slingshots, drop targets, lanes, saucer, autoplay attract
  - `11`: **Murmuration** — up to 1200 starling boids with startle waves, player or auto hawk, dithered sunset & lake
  - `12`: **ClothLab** — tearable 3D Verlet cloth (curtain, flag, laundry) with wind, grab and cut, two-sided shaded triangles
- `$5003` (`MMCX_CMD`, W): Write `1` to immediately execute one coprocessor step & queue swap; write `2` to reset the active coprocessor kernel.
- `$5004` (`MMCX_IRQ_LINE`, W): Scanline number (`0..239`) for `/IRQ`.
- `$5005–$5007` (`PRG_BANK0..2`, W): 8 KB PRG-ROM bank for `$8000`, `$A000`, `$C000`.
- `$5008` (`CHR_BANK`, W): 8 KB CHR bank when `CANVAS_EN = 0`.
- `$500F` (`MMCX_ID`, R): Returns `0x58` (`'X'`).

### Direct Canvas Ports (Mode 0)
- `$5010` (`CANVAS_X`, W): Pixel X (`0..255`)
- `$5011` (`CANVAS_Y`, W): Pixel Y (`0..239`)
- `$5012` (`CANVAS_ATTR`, W): Sliver palette (`0..3`)
- `$5013` (`CANVAS_PIXEL`, W): Write 2-bit color (`0..3`) at `(X, Y)` with `CANVAS_ATTR` (auto-increments X)
- `$5014` (`CANVAS_CLEAR`, W): Fill back buffer with color (`bits 0..1`) and attr (`bits 2..3`)

### MMCX Expansion Audio (`$5020–$503F`)
4-channel cartridge synth mixed into `NesApu`:
- **Channels 0–2 (Wavetable Synth):** `$5020 + ch*4`
  - `+0`: Period Low (8-bit)
  - `+1`: Period High (`bits 0..3`) + Waveform select (`bits 4..5`: `0`=saw, `1`=pulse25, `2`=tri, `3`=organ) + Enable (`bit 7`)
  - `+2`: Volume (`0..15`)
- **Channel 3 (Cart Percussion / Noise):** `$502C–$502E`
  - `$502C`: Trigger (`0`=off, `1`=kick, `2`=snare, `3`=hihat)
  - `$502D`: Volume (`0..15`)
- `$502F`: Master expansion audio enable (`bit 0`) & global volume (`bits 4..7`)

## 5. Coprocessor Mailbox (`$6000–$60FF`)

Each coprocessor kernel reads/writes structured state in `$6000–$60FF`:
- **`$6000` (`INPUT_PAD1`, W):** 6502 writes controller 1 state each frame (`A, B, Sel, Start, U, D, L, R`)
- **`$6001` (`INPUT_PAD1_NEW`, W):** Newly pressed buttons this frame
- **`$6002–$6003` (`FRAME_CNT`, R):** 16-bit coprocessor frame counter
- **`$6004–$600F`:** Kernel-specific inputs (camera, cursor, action, world coords)
- **`$6010–$603F`:** Kernel-specific telemetry read back by 6502 (score, HP, hull, depth, biome ID, colonist count, resource counts, SFX event triggers so 6502 can fire crisp 2A03 sound effects!)
- **`$6020–$602D` (Audio Bridge Convention):** Used by `SynthStudio` (Mode 8) to mirror live MMCX expansion audio register values (`$5020–$502D`) for the 6502 to commit each frame. Modes 9–12 drive the same bridge from a shared kernel-side music player (`MmcxMusic.h`) with the shared 6502 shell `dev/common/bridge.inc`, which also maps `MB_SFX` bits to 2A03 hits: bit0 percussion retrigger, bit1 high blip, bit2 noise burst, bit3 low thud, bit4 rising chirp.
