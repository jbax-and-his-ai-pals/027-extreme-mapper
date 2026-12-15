# Playtest: four new extreme-mapper ROMs

**Time:** ~10 min · **Where:** emulator (desktop) · **Card:** none (027 is not an orchestrator project)

## What changed
There are four new homebrew games next to the original eight. **Galaxy Forge** collides galaxies of 4,096 stars. **Neon Pinball** is a full physics pinball table. **Murmuration** has you hunting a flock of up to 1,200 starlings as a hawk over a sunset lake. **Cloth Lab** gives you a curtain, a flag and a laundry sheet to drag around and tear. Each one plays its own music and plays itself when left alone.

## Setup
1. Close any open Mesen window.
2. Double-click each launcher in `play/` in turn: `Play Galaxy Forge.cmd`, `Play Neon Pinball.cmd`, `Play Murmuration.cmd`, `Play Cloth Lab.cmd`.

## Do this, and expect
1. Galaxy Forge: watch for 10 seconds without touching anything → **Expect:** a blue and an orange spiral swing past each other, throw off long curved tails, and the camera slowly circles. A rumble and a falling tone play at the closest pass.
2. Galaxy Forge: press Select three times, waiting a few seconds after each → **Expect:** FLYBY (a small galaxy tears an arm off a big one), RING (a blue disk becomes an expanding ring), TRIPLE (blue, orange and pink galaxies fall together). D-pad orbits the camera, A/B zoom.
3. Neon Pinball: watch the demo for 15 seconds → **Expect:** the ball launches itself, bumpers flash and ping, the score climbs, and "DEMO PLAY" blinks in the side panel.
4. Neon Pinball: press A, hold Down for a second, release → **Expect:** "PLAYER UP", the plunger pulls back and launches the ball. B/Left and A/Right flip the flippers, and draining all 3 balls shows GAME OVER.
5. Murmuration: watch for 10 seconds → **Expect:** a dark flock wheels over a dithered sunset, and when the hawk dives, a visible wave of panic ripples through the flock. The sun reflects in the lake.
6. Murmuration: fly the hawk with the D-pad, hold A to dive into the flock, press B → **Expect:** the HUD switches to "YOUR HAWK", diving through birds raises CAUGHT, and B fires a ring that scatters the whole flock.
7. Cloth Lab: watch for 15 seconds → **Expect:** a red curtain billows, a cursor grabs and swings it, and later slashes a hole that tears open. The gold lining shows wherever it folds over.
8. Cloth Lab: move the cursor onto the cloth, hold A and drag, then hold B and sweep across it, then press Select and Start → **Expect:** the cloth stretches and can rip if pulled hard, B cuts a gash, Select goes to FLAG and then LAUNDRY, and Start changes the wind (OFF, BREEZE, GALE).

## Pass if
- All four run at full speed with no visible slowdown, and every control listed above does what it says.
- Each one keeps playing by itself for a minute without freezing, going blank, or the ball/flock/cloth vanishing for good.

## Fail if
- Any ROM shows a black screen, freezes, or stutters noticeably.
- The pinball ball passes through a flipper or wall, or gets stuck somewhere for more than about 5 seconds.

## Tell me
Reply in chat with **pass**, **fail: <step number and what happened>**, or **unsure: <why>**, plus:
- Which of the four is the most fun, and which would you cut?
- Pinball: does flipping feel snappy enough to aim shots, or floaty?
- Is the music in any of them grating enough to change?

## Already checked for you
Every game builds and starts. I looked at screenshots from every scenario and scene of the four new ones, including runs of several minutes, a pinball game played to GAME OVER, and the 1,200-bird flock. I couldn't hear anything, so the music and sound effects are untested.
