# RPMegaRaider

<!-- rp6502
preset: llvm-mos/Release
publish: RPMegaRaider.zip
frames: 300
-->
[![RPMegaRaider](https://jasonfrowe.github.io/RPMegaRaider/RPMegaRaider/screenshot.png)](https://jasonfrowe.github.io/RPMegaRaider/RPMegaRaider/)

▶ **[Play it in your browser](https://jasonfrowe.github.io/RPMegaRaider/RPMegaRaider/)**

Escape the data vault in a retro action-platformer built for RP6502 with llvm-mos.

You play as a raider dropped into a giant scrolling maze full of hostile security drones, power pickups, and one very expensive Terminus reward. Grab points, survive the swarm, and leave through the exit portal when you decide the run is done.

## What This Game Is

- 320x240 pixel-art action with smooth camera scrolling in a huge 800x600 tile world.
- Dual tile layers (foreground collision + background parallax) streamed from ROM.
- Sprite-based player and enemy system with shield hits, enemy respawns, and hazard pressure.
- OPL music + SFX tuned for arcade pacing.

## Objective

- Explore and score as much as possible.
- Exit through the portal to end the run on your terms.
- There is no shard requirement to finish.

## Scoring

- Charge Pack: 1,000
- Memory Shard: 10,000
- Terminus pickup: 50,000
- Exit bonus: 23,000
- Shield collision penalty: -250

Perfect-score target is 300,000.

## Controls

| Action | Gamepad | Keyboard |
|---|---|---|
| Run | Left stick or D-pad | Left, Right |
| Climb | Left stick or D-pad | Up, Down |
| Jump | A | Space |
| Pause | Start | Enter, P or Esc |

The menus work with either: up and down, then Jump or Start. B or Esc goes back. The pause has *Resume* and
*Title screen*; the title has *Quit* if a launcher, such as the [Arcade](https://github.com/jasonfrowe/RP6502_Arcade), started the game.

The line at the top shows the shield's charges, the score and the shards. Without a charge the next hit is the last.
The best score is kept in `MEGARAID.DAT`.

## Build

Requirements:

- A recent llvm-mos, installed as in the [Picocomputer SDK guide](https://picocomputer.github.io/sdk.html#installing-the-prerequisites)
- CMake 3.28+
- Python 3
- VS Code with CMake Tools and RP6502 tooling

Configure and build:

    cmake --preset llvm-mos/Release
    cmake --build --preset llvm-mos/Release

Output package:

- build/llvm-mos/release/RPMegaRaider/RPMegaRaider.rp6502

## Run / Deploy

From VS Code:

- Use Start Debugging (F5) to build and run: RP6502-EMU in the emulator, RP6502-PICO on hardware.

From terminal tools:

    python tools/rp6502.py term

If your serial or upload target is different, adjust local RP6502 tool settings for your machine.

## Project Layout

- src/main.c: game loop, state transitions, camera, render orchestration
- src/stream.c: map streaming and ring-buffer commits
- src/runningman.c: player movement, pickups, collision, win/lose
- src/enemy.c: enemy behaviors, activation, drawing
- src/hud.c: text, and the line at the top
- src/menus.c: title, pause and end
- images/: sprite, tile, palette, and maze assets
- music/: music data
- tools/: asset and helper generators

## Links

- Picocomputer: https://picocomputer.github.io
- llvm-mos: https://llvm-mos.org/
- RP6502 examples: https://github.com/picocomputer/examples
