# MMCX — Extreme PPU-Coherent Coprocessor (NES 2.0 Mapper 3841)

**"Authentic NES, Unlimited Backend."**
Every pixel passes through the stock 256×240 NES PPU pipeline (54-color master palette, 4 background palettes per 8×1 sliver, authentic scanline timing), obeying the 72-pin cartridge connector rule (`dev/tools/check-connector.py`).

## Quick Start (`play/`)

- **[play/Play Starflight 3D.cmd](play/Play%20Starflight%203D.cmd)** — **60fps 3D Space Combat** (`Mode 1: Gfx3D`). Flat-shaded, 4×4 Bayer-dithered 3D polygons, starfield, dual lasers (`A`), boost/barrel-roll (`B`), D-pad flight, 2A03 SFX + MMCX 4-channel expansion synthwave.
- **[play/Play Colony Sim.cmd](play/Play%20Colony%20Sim.cmd)** — **Deep Colony & Cellular Automata** (`Mode 2: ColonySim`). Falling sand, flowing water & lava (cooling to obsidian), and autonomous ore-mining colonists. D-pad moves cursor, `A` applies tool, `B`/`Select` cycles tool (`DIG`, `WTR`, `LAVA`, `SAND`, `WALL`, `SIM`), `Start` pauses.
- **[play/Play World Stream.cmd](play/Play%20World%20Stream.cmd)** — **Seamless Multi-Biome Open World** (`Mode 3: WorldStream`). Continuous zero-loading-screen traversal across 5 biomes (Coast, Canyon, Crystal, Magma, Citadel) with per-sliver streamed tiles, `A` astral sonar pulse, `B` dash, and biome-adaptive expansion audio.
- **[play/Play Crypt 3D.cmd](play/Play%20Crypt%203D.cmd)** — **First-Person Dungeon Raycaster** (`Mode 4: Crypt3D`). 60fps textured DDA walls with distance fog, patrolling skull wraiths, crystal pickups, `A` plasma blaster, `B`+D-pad strafe, `Select` minimap toggle.
- **[play/Play Turbo Outrun.cmd](play/Play%20Turbo%20Outrun.cmd)** — **Super Scaler Arcade Racer** (`Mode 5: TurboOutrun`). Pseudo-3D highway with hills, curves, synthwave sun, rival cars, `A` gas, `B` nitro boost, `Down` brake, `Select` theme (`SUNSET`/`NEON`/`CANYON`).
- **[play/Play Fractal Scope.cmd](play/Play%20Fractal%20Scope.cmd)** — **Fractal & Demoscene Explorer** (`Mode 6: FractalScope`). Real-time Mandelbrot, animated Julia, plasma, and polar warp tunnel with live 2A03/MMCX audio spectrum visualizer. D-pad pans, `A`/`B` zoom, `Select` switches mode, `Start` toggles auto-fly.
- **[play/Play Voxel Flight.cmd](play/Play%20Voxel%20Flight.cmd)** — **Voxel Terrain Flight** (`Mode 7: VoxelFlight`). Real-time 256×256 heightmap raymarching with checkpoint rings across 3 worlds (`ISLANDS`/`CANYONS`/`VOLCANO`). D-pad steers/climbs, `A` afterburner, `B` slow cruise, `Select` switches world.
- **[play/Play Synth Studio.cmd](play/Play%20Synth%20Studio.cmd)** — **4-Track Expansion Synth Tracker** (`Mode 8: SynthStudio`). Interactive 16-step sequencer with 4 live oscilloscopes and 4 preset songs (`Select`). D-pad moves cursor, `A` edits note/drum, `B` clears or cycles waveform, `Start` plays/pauses.
- **[play/Play Galaxy Forge.cmd](play/Play%20Galaxy%20Forge.cmd)** — **Colliding-Galaxy N-Body Sandbox** (`Mode 9: GalaxyForge`). 4096 stars around massive cores form tidal tails, bridges and ring galaxies; each 8×1 sliver takes the palette of the galaxy that owns it. D-pad orbits the camera, `A`/`B` zoom, `Select` scenario (`MERGER`/`FLYBY`/`RING`/`TRIPLE`), `Start` pauses.
- **[play/Play Neon Pinball.cmd](play/Play%20Neon%20Pinball.cmd)** — **Physics Pinball Table** (`Mode 10: NeonPinball`). 8 substeps per frame, capsule flippers, pop bumpers, slingshots, drop targets, rollover lanes, saucer, ball save and multipliers. Attract mode plays itself; `B`/`Left` and `A`/`Right` flip, hold `Down` to pull the plunger, `Select` toggles demo play.
- **[play/Play Murmuration.cmd](play/Play%20Murmuration.cmd)** — **Starling Flock Boids** (`Mode 11: Murmuration`). Up to 1200 silhouetted birds over a 9-step dithered sunset and lake, with startle waves when the hawk dives. D-pad flies the hawk, `A` dives, `B` screeches, `Select` flock size, `Start` pauses.
- **[play/Play Cloth Lab.cmd](play/Play%20Cloth%20Lab.cmd)** — **Tearable 3D Cloth** (`Mode 12: ClothLab`). 33×21 Verlet cloth with wind gusts, drawn as shaded two-sided triangles. D-pad moves the cursor, hold `A` to grab and drag, hold `B` to cut, `Select` scene (`CURTAIN`/`FLAG`/`LAUNDRY`), `Start` wind (`OFF`/`BREEZE`/`GALE`).

### Direct canvas homebrews

These three use **Mode 0**. The 6502 runs the game, writes pixels through `$5010–$5014`, and requests each buffer swap. They share [direct.inc](dev/common/direct.inc) and work with the existing MMCX build of Mesen.

- **[Play Rift Loop](play/Play%20Rift%20Loop.cmd)** — Slip through the gap as each red ring crosses your blue orbit. **Left / Right** steer, **A** doubles speed, and **Start** pauses or restarts after losing all three lives. Gates get faster at 5 and 12 clears.
- **[Play Lumen](play/Play%20Lumen.cmd)** — Switch off all 25 lamps. Move with the **D-pad** and press **A** to flip a lamp and its orthogonal neighbors. **B** points to a useful move, **Start** retries, and **Select** skips ahead. Press **A** after a solve to advance through 12 boards.
- **[Play Petal Wave](play/Play%20Petal%20Wave.cmd)** — Draw mirrored curves to a pentatonic synth loop. **Left / Right** change the arm ratio, **Up / Down** adjust phase drift, and either change starts a new drawing. **A / B** shift ink colors, **Start** freezes or resumes, and **Select** clears the canvas.

## Architecture & Building

- [docs/spec-v0.1.md](docs/spec-v0.1.md) — full MMCX hardware, register, canvas, audio, and mailbox specification.
- `dev\tools\build-mesen.bat` — runs `check-connector.py` and builds the `dev\mesen2` fork (Release x64).
- `dev\tools\build-demos.bat` — assembles all demo ROMs into `build/` and `play/`.
