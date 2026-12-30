# Samurai Beat 'em Up

A side-scrolling beat 'em up written in C-style C++ with SDL2 as its only library. All the game code is in one file, `main.cpp`.

I made this project in my first year of university, at Gdańsk University of Technology (first semester, winter 2025/26). I cleaned it up in December 2026.

![Gameplay: the samurai fighting enemies while the combo and hit counters update](docs/gameplay.gif)

<p>
  <img src="docs/menu.png" width="49%" alt="Main menu">
  <img src="docs/combo.png" width="49%" alt="Fight with the combo text and a hit streak of 8">
</p>

## Features

- Combo moves read from a buffer of recent key presses.
- Four enemy types: a lizard that charges, a dragon that shoots fireballs, a demon that lines up before it rushes, and a chaser that walks up to you (not placed in the default stage).
- Parallax background with 8 layers.
- Depth sorting, so characters and rocks overlap correctly.
- Stage layout loaded from a text file.
- Hit streaks: each hit in a streak is worth more points than the one before.
- High-score table saved to `scores.txt`.

To win, defeat every enemy and walk to the right end of the stage.

## Controls

| Key | Action |
|---|---|
| `A` / `D` | Move left / right |
| `W` / `S` | Move up / down |
| `Space` | Jump |
| `Q` | Light attack |
| `E` | Heavy attack |
| `R` | Shield (stays up until your next attack; you cannot walk while it is up) |
| `N` | Restart |
| `P` | Developer overlay (combo buffer and player state) |
| `Esc` | Quit (in game or menu), back to menu (other screens) |
| `Enter` / `N` | Start a game (menu) |
| `H` | High scores (menu) |
| `Enter` | Save your name (after a game) |

### Combos

| Keys | Move |
|---|---|
| `Q` `E` `Q` | Special attack 1 |
| `Q` `Q` `E` | Special attack 2 |
| `Q` `W` `Q` | Dash attack |

Press each key within one second of the previous one. `Q` and `E` only count once the previous attack has finished.

## Build and run

Debian or Ubuntu:

```sh
sudo apt install g++ make libsdl2-dev
```

macOS with Homebrew (you also need the Xcode command line tools):

```sh
brew install sdl2
```

Then, from the project folder:

```sh
make
make run
```

The game runs fullscreen. It loads `images/` and `stage.txt` from the current folder.

`make debug` builds with AddressSanitizer and UndefinedBehaviorSanitizer. Run `make clean` before going back to a normal build. On Linux, LeakSanitizer may report a small leak from libdbus, which SDL loads. It is not from the game.

## How it works

- **Game loop.** `main` handles input, updates and draws once per frame. `UpdateLogic` scales movement and timers by the frame time (`delta`), capped at 0.05 s.
- **State machines.** `GameState` picks the current screen. `EntityState` says what a character is doing, and `stateTimer` says for how long.
- **Combos.** `AddComboInput` keeps the last 10 keys and clears them after a pause. `CheckComboPattern` compares the newest ones with a move's sequence.
- **Depth sorting.** `DrawGame` bubble-sorts the player, enemies and rocks by their `y` position, then draws them from back to front.
- **Sprites.** `LoadStitchedAnim` joins numbered BMP files into one sprite sheet. `FlipAnim` mirrors each frame to make the left-facing version.
- **Stage loading.** `load_stage` reads the file twice: once to count rocks and enemies, then again to fill the arrays it allocated.

## Stage files

The format of `stage.txt` is described in [STAGE_FORMAT.md](STAGE_FORMAT.md).

## Known limitations

- There is only one stage.
- The demon cannot attack you if you stand near the top or bottom edge of the walkable area.
- The dragon's bite animation does no damage. Only its fireballs do.
- Since the cleanup, the game has been tested on Linux only.

## Art and credits

The screenshots above use a samurai character and some other graphics that are not in this repository. A fresh clone uses placeholder sprites and plain text instead:

<img src="docs/fresh-clone.png" width="70%" alt="The game as it looks in a fresh clone, with a placeholder swordsman and rocks">

Enemy sprites and backgrounds are by [CraftPix.net](https://craftpix.net/), under [OGA-BY 3.0](https://static.opengameart.org/OGA-BY-3.0.txt). Sources and details are in [images/CREDITS.md](images/CREDITS.md).

The 8x8 font (`images/cs8x8.bmp`) and the original `DrawString` function come from the starter code given out in the course.
