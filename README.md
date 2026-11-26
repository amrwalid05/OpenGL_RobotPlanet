# Robot Planet: Escape From The Corrupted Valley

OpenGL C++17 game for the Computer Graphics project. This version does not use Unreal, Unity, DirectX, or any game engine.

## Requirements

- Windows
- CMake
- MinGW-w64 with `g++` and Ninja on PATH, or Visual Studio 2022 with C++ desktop tools
- OpenGL and GLU, available with Windows
- Optional: FreeGLUT. If FreeGLUT is not installed, the project builds with a Win32 OpenGL fallback.

## Build

Open a terminal in this folder and run:

```bat
build_windows.bat
```

Or manually with Visual Studio 2022:

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
```

## Run

```bat
build\Release\OpenGL_RobotPlanet.exe
```

## Controls

- `ENTER`: start from the title screen
- Mouse movement: continuous look-around camera; while playing, the cursor recenters automatically so turning does not stop at the screen edge
- Left mouse button: shoot
- Right mouse button: dash after unlocking Dash Upgrade
- `W/A/S/D`: move relative to camera direction
- Arrow keys: move relative to camera direction
- Mouse is not required
- `SPACE`: shoot
- `H`: use health potion
- `J`: use shield potion
- `G`: throw grenade
- `E`: interact, collect power cells, use merchant
- `K`: open or close skill tree
- `1-6`: buy shop items or unlock skill tree items
- `R`: restart the whole game
- `ESC`: quit

## Feature Checklist

- Start, playing, win, and game over states.
- Robot player made from cubes and cylinders.
- Follow camera using `gluLookAt`, with mouse-look and camera-relative movement.
- Health, shield, currency, score, skill points, inventory, active skill list, live damage/speed/shield stats, objective, subtitles, and boss health HUD.
- Polished graphics pass: bright star dome that follows the camera, low horizon stars around the whole level, sparkling ground stardust, animated nebula, distant planet/ring, layered fog, multiple colored OpenGL lights, height-varied alien terrain, glowing animated crystals/plants, richer robot/enemy/boss primitive models, ship beacon beam, projectile trails, muzzle flashes, explosion effects, camera smoothing/shake, and cleaner HUD/crosshair.
- Purple space background, very dense visible star field around both sky and ground, alien rocks, crystals, glowing plants, ruins, cliffs/platforms, corrupted valley cracks, boss arena, objective guide markers, and ship beacon.
- Expanded level route: crash site, dog area, crystal power-cell gate, merchant, longer and stronger Titan Gate valley with 3 destructible corruption pillars, final corrupted basin, boss arena, and distant ship escape.
- Zombie space dogs, zombie aliens, zombie giants, and final boss.
- Dog chase AI, faster alien chase/patrol AI, faster giant heavy melee AI, stronger boss claw, larger shockwave, denser projectile burst, charge, very high final boss health, and rage phase.
- Bullets, grenades, distance collisions, hazard ground, breakable crystals, destructible Gate 2 pillars, currency, merchant shop, higher-cost skill tree with visible gameplay changes, first power-cell gate puzzle, second Titan Gate that opens after destroying 3 large corruption pillars, and win trigger.
- Score and S/A/B/C ranking on win or game over.
- Particle effects for bullets, crystal breaks, grenade explosions, boss rage, and hits.

## Notes

The game uses simple OpenGL primitives so it is suitable for a Computer Graphics course demonstration. No external models, engines, or asset packs are required.
