# MMCX — Extreme PPU-Coherent Coprocessor (NES 2.0 Mapper 3841)

**"Authentic NES, Unlimited Backend."**
Every pixel passes through the stock 256×240 NES PPU pipeline (54-color master palette, 4 background palettes per 8×1 sliver, authentic scanline timing), obeying the 72-pin cartridge connector rule (`dev/tools/check-connector.py`).

## Quick Start (`play/`)

- **[play/Play Starflight 3D.cmd](play/Play%20Starflight%203D.cmd)** — **60fps 3D Space Combat** (`Mode 1: Gfx3D`). Flat-shaded, 4×4 Bayer-dithered 3D polygons, starfield, dual lasers (`A`), boost/barrel-roll (`B`), D-pad flight, 2A03 SFX + MMCX 4-channel expansion synthwave.
- **[play/Play Colony Sim.cmd](play/Play%20Colony%20Sim.cmd)** — **Deep Colony & Cellular Automata** (`Mode 2: ColonySim`). Falling sand, flowing water & lava (cooling to obsidian), and autonomous ore-mining colonists. D-pad moves cursor, `A` applies tool, `B`/`Select` cycles tool (`DIG`, `WTR`, `LAVA`, `SAND`, `WALL`, `SIM`), `Start` pauses.
- **[play/Play World Stream.cmd](play/Play%20World%20Stream.cmd)** — **Seamless Multi-Biome Open World** (`Mode 3: WorldStream`). Continuous zero-loading-screen traversal across 5 biomes (Coast, Canyon, Crystal, Magma, Citadel) with per-sliver streamed tiles, `A` astral sonar pulse, `B` dash, and biome-adaptive expansion audio.

## Architecture & Building

- [docs/spec-v0.1.md](docs/spec-v0.1.md) — full MMCX hardware, register, canvas, audio, and mailbox specification.
- `dev\tools\build-mesen.bat` — runs `check-connector.py` and builds the `dev\mesen2` fork (Release x64).
- `dev\tools\build-demos.bat` — assembles all three `.nes` ROMs into `build/` and `play/`.
