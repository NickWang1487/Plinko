# Plinko

[English](README.md) | [繁體中文](README.zh-TW.md)

Plinko is a Windows desktop arcade game built with C++, Raylib, and 64-bit MASM. Drop balls onto an 8 × 9 pegboard, earn points from the nine scoring slots, buy upgrades, raise a companion through its evolution stages, and defeat a sequence of timed bosses.

## Gameplay and objective

- A new run starts with **150 points**, **3 HP**, and nine slots scored **2, 5, 10, 25, 100, 25, 10, 5, 2** from left to right. A ball costs **10 points** to launch.
- Choose a launch column with the left and right arrow keys. Each ball descends one row per simulation step and moves left or right according to the board's weighted random physics. It scores when it reaches the bottom slot.
- The board starts with two coin pins. Their reward is available during a five-second active window in each twenty-second cycle; hitting an active coin pin awards points equal to the current highest slot value.
- Split pins create an extra ball when hit. Buy up to eight split pins; once all eight are placed, click **REROLL** to spend 50 points and reposition all eight.
- Buy upgrades from the shop to improve slot values, add split pins, restore HP, or feed the companion. The companion's appearance evolves as the Eat count reaches its displayed milestones.
- Timed boss challenges arrive in waves. Score enough during the timer to defeat the boss and earn 80 bonus points. Missing the target costs 1 HP. Ordinary bosses target 10 times the highest slot value; bosses 4, 8, and 12 target the run's highest score plus 2. Restarting or pressing **R** clears that high-score record. Every fourth boss has special artwork. Defeat boss 12 to complete the main run.
- **Bankruptcy** occurs when no balls remain and the score is below the 10-point launch cost. The game spends one HP and restores the score to 150; bankruptcy with only one HP left ends the run. A failed boss challenge can also end the run if it reduces HP to zero.
- After victory or defeat, choose **Restart** or **Quit**. **R** resets a run while gameplay is active.

## Controls

| Input | Action |
| --- | --- |
| Left / Right arrow | Move the dropper between the nine launch columns |
| Space | Drop a ball; holding Space repeats drops at a short interval while affordable |
| 1–4 (top row or keypad) | Buy the corresponding shop item |
| Left-click a shop card | Buy that item |
| Left-click **REROLL** | When at eight split pins, spend 50 points to relocate all eight |
| R | Reset the current run to its initial state |
| Esc or click the gear | Open or close Settings |
| Click **Continue** in Settings | Return to play |
| Click **Back to Desktop** | Exit the game |
| F11 | Toggle borderless full-screen and centered 1280 × 800 window modes |
| M | Toggle audio mute |
| N | Skip to the next music track |
| Click **Restart** / **Quit** on the end screen | Start a fresh run / exit |

## Shop

Prices are shown in the UI and rise for repeatable upgrades as described below. Purchases are disabled after the end screen appears.

| Key | Item | Starting price | Effect |
| --- | --- | ---: | --- |
| 1 | Slot +2 | 30 | Adds 2 points to every slot; its price rises by 15 each purchase. |
| 2 | +1 Split Pin | 75 | Adds a split pin at a random available board position; maximum 8. Its price rises by 50 each purchase. |
| 3 | Heal +1 HP | 60 | Restores 1 HP, up to 3. Its price rises by 20 each purchase. |
| 4 | Eat (Evolve) | 25 | Increases the companion's Eat count; price rises by 25% plus 10, capped at 9999. |

The reroll button appears only after reaching the split-pin maximum. It costs 50 points and replaces all eight split-pin positions; placement scans available cells until all eight are placed.

## Architecture

The game uses a small native-code architecture with a shared state block between the C++ frontend and MASM simulation:

```text
Raylib window and frame loop (src/main.cpp)
        ├── input, layout, presentation state, event log, asset loading
        ├── renderer (src/renderer.cpp)
        ├── audio manager (src/sound_fx.cpp)
        └── C ABI bridge (include/asm_bridge.h)
                ├── state and tables (asm/board_data.asm)
                └── simulation and rules (asm/physics.asm)
```

### C++ and Raylib

- **`src/main.cpp`** initializes the window, audio, fonts, and image assets; runs the frame loop; handles keyboard and mouse input; advances the simulation at a fixed 0.14-second interval; consumes MASM events; and cleans up resources. It also keeps presentation-only state such as animation timers and the event log.
- **`src/renderer.cpp`** computes the three-column responsive layout and draws the board, balls, scoring slots, side panels, boss status, shop, companion card, settings dialog, and end screen. Rendering reads shared game state but does not decide game outcomes.
- **`src/sound_fx.cpp`** creates synthesized sound effects, scans `music/` for supported tracks, loops through the playlist, and provides synthesized background music when no external track is available. Audio update and mute/track controls are managed here.
- **`src/ime_helper.cpp`** disables the Windows input method editor for the game window.
- **`include/game_types.h`** contains UI/layout and animation data structures plus board dimensions (8 rows, 9 columns) and the 128-ball capacity.
- **`include/asm_bridge.h`** declares the shared state and MASM functions with C linkage so C++ can call the assembly routines.

### MASM game core

- **`asm/board_data.asm`** allocates the global game state, event queue, 9 slot scores, 8 × 9 pin grid, 128 ball records, shop prices, and per-cell right-movement weights.
- **`asm/physics.asm`** owns game rules and state transitions. C++ calls `Asm_Init`, `Asm_SpawnBall`, `Asm_Step`, `Asm_BuyUpgrade`, `Asm_RerollSplitPins`, and `Asm_ClearEvent` through the bridge. It handles ball movement, random direction selection, collisions, scoring, coin timing, boss waves, bankruptcy, shop effects, and end-state detection.
- MASM reports events through parallel code/value arrays (`g_EventCodes`, `g_EventVals`) rather than drawing or playing sounds. C++ converts those events into readable log messages and audio cues.

### Simulation details

- The frontend calls `Asm_Step` every 0.14 seconds, or about 7.1 simulation ticks per second. The physics core stores each ball's active state and previous/current row and column; the renderer interpolates between those positions for animation.
- Movement is randomized using a deterministic linear congruential generator and a 8 × 9 right-weight table. The outer columns are clamped so balls stay on the board.
- Hitting a split pin spawns another ball. Coin pins are checked against the shared cycle timer. Slot values and shop prices are mutable state, so upgrades affect later rewards and boss targets.
- Boss timers and cooldowns use simulation ticks. Ordinary boss targets are ten times the highest slot value; bosses 4, 8, and 12 use the highest score reached in the current run plus 2. Defeating a boss adds 80 points and advances the wave; failure costs one HP.
- The event queue has capacity for 64 pending entries. The C++ event consumer clears it after processing.

## Project files

```text
Plinko/
├── asm/
│   ├── board_data.asm      # Shared data and initial tables
│   └── physics.asm         # Simulation, score, shop, boss, and survival rules
├── boss/                   # Boss artwork (boss_4.png, boss_8.png, boss_12.png)
├── build/                  # MASM object files generated by build.bat
├── include/
│   ├── asm_bridge.h        # C++/MASM interface
│   ├── game_types.h        # Layout, UI, and animation structures
│   └── sound_fx.h          # Audio interface and state
├── music/                  # Optional MP3, OGG, or WAV background tracks
├── pet/                    # Companion stage images (pet_1.png through pet_7.png)
├── src/
│   ├── ime_helper.cpp      # Windows IME helper
│   ├── main.cpp            # Initialization, input, frame loop, and event handling
│   ├── renderer.cpp        # Layout and drawing
│   └── sound_fx.cpp        # Music and sound effects
├── build.bat               # MASM and C++ build script
└── README.md
```

Optional `assets/bg.png` and `assets/font.ttf` files are loaded when present. If no custom font is available, the program tries the Windows Consolas Bold font and then Raylib's default font. Boss and companion images are also optional; the UI uses drawn fallback artwork where available.

## Build and run

The checked-in build script targets Windows and currently expects:

- Visual Studio's x64 MASM assembler (`ml64.exe`) at the path configured in `build.bat`.
- A 64-bit MinGW `g++` compiler on `PATH`.
- Raylib headers and libraries under `C:\raylib` (the path is set by `RAYLIB_DIR` in `build.bat`).

From the project root, run:

```bat
build.bat
```

The script creates `build/board_data.obj` and `build/physics.obj`, links the C++ sources and objects into `plinko.exe`, and launches it. To use another Visual Studio or Raylib installation, update `ML64_EXE` or `RAYLIB_DIR` in `build.bat` first. The executable expects its `boss/`, `pet/`, and optional `music/` folders to be available relative to the working directory (it also checks the parent directory for boss and pet art).

## Runtime dependencies and assets

Keep `raylib.dll` beside `plinko.exe` when running a build that links the Raylib DLL. Music files in `music/` are discovered at runtime, sorted by filename, and played in sequence; supported extensions are `.mp3`, `.ogg`, and `.wav`. Missing optional images or music do not prevent the game from starting.
