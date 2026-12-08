# sokobani.c

[![CI](https://github.com/HilthonTT/sokobani.c/actions/workflows/ci.yml/badge.svg)](https://github.com/HilthonTT/sokobani.c/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A box-pushing puzzle game written in C11.

![sokobani gameplay](docs/screenshot.png)

- 30 classic levels that ramp up from a single crate to seven, 15 Gadgets levels built around new mechanics and 10 Steelworks levels built around steel crates, every one checked against the solver in the test suite. Each pack moves through a warehouse, a garden and a quarry look ten levels at a time.
- Mechanics beyond plain box pushing: ice that boxes slide across, water that a box sinks into and fills, pressure plates that open doors, colored boxes that only count on goals of their own color, a limited number of pulls, steel crates too heavy to slide or pull, and coins to pick up along the way.
- A main menu, a level select that shows which levels you have solved and how many stars each earned, and a pause menu.
- Saved progress: your best moves and pushes for every level you solve, kept between runs.
- Custom levels: load XSB packs from a `levels` folder, the clipboard, a dropped file or the command line.
- Keyboard or full mouse control: click a cell to walk there, click a box to see where it can go, then click a highlighted cell to push it there.
- A built-in solver (`Tab`) that solves the current level from where you are and plays the solution back, searching in the background so the game never freezes.
- Hints (`G`): the solver points out the next box to push and which way, without playing the rest.
- Deadlock warnings: a box that can no longer reach a goal turns red, so you know to undo.
- Settings for volume, animation speed, instant moves, box markers that do not rely on color, fullscreen and key bindings, all saved between runs.
- Gamepad support, menus included.
- Undo and redo, zoom and pan, sound effects, and a little celebration when a box lands on a goal or a level is solved.

| Main menu                     | Level select                              |
| ----------------------------- | ----------------------------------------- |
| ![Main menu](docs/menu.png)   | ![Level select](docs/level_select.png)    |

## Download

[Play it in your browser](https://hilthontt.github.io/sokobani.c/play/), nothing to install. Your progress and settings are kept in the browser.

Prebuilt binaries for Windows (x86_64), Linux (x86_64) and macOS (Apple Silicon) are on the [releases page](https://github.com/HilthonTT/sokobani.c/releases/latest). Unpack the archive and run `sokobani` (`sokobani.exe` on Windows). It needs nothing else: the assets are built into the program, and it changes nothing on your system except its data folder, which holds the user levels described under [Custom levels](#custom-levels) and your [saved progress](#progress-and-stars).

The binaries are built by GitHub Actions from the release tag and are not code-signed, so Windows SmartScreen and macOS Gatekeeper warn the first time you run them. Each release lists SHA-256 checksums, and `gh attestation verify <file> --repo HilthonTT/sokobani.c` checks that a file came from this repository's build.

## Requirements

- A C11 compiler (GCC or Clang; on Windows, MinGW-w64)
- GNU Make, `curl` and `tar`
- [raylib](https://www.raylib.com/) 5.5. If `pkg-config` finds an installed raylib it is used; otherwise `make` downloads and builds raylib into `build/deps/`. On Debian/Ubuntu that needs the X11 and OpenGL headers:

  ```sh
  sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
  ```

- Optional: `clang-format` and `clang-tidy` for formatting and linting

## Building

```sh
make                  # debug build -> build/debug/sokobani
make BUILD=release    # optimized build -> build/release/sokobani
make BUILD=sanitize   # ASan + UBSan build
make run              # build and run
make web              # browser build -> build/release-web/sokobani.html
```

`make web` needs [Emscripten](https://emscripten.org/docs/getting_started/downloads.html)'s `emcc` on the `PATH`. Browsers will not run it from a `file://` URL, so serve the folder, for example with `python3 -m http.server -d build/release-web`, and open `sokobani.html`. In the browser there is no Quit, **Open file** takes the place of **Open folder**, and searches run between frames, since there is no background thread.

Use `CC=clang` or `CC=gcc` to pick a compiler and `WERROR=1` to treat warnings as errors. Run `make clean` after switching compilers.

On Windows, build from an [MSYS2](https://www.msys2.org/) MINGW64 shell with `pacman -S make mingw-w64-x86_64-gcc` installed. A MinGW-w64 compiler is detected automatically, from MSYS2 or as a cross compiler on Linux (`make CC=x86_64-w64-mingw32-gcc`), and the build goes to `build/<mode>-windows/sokobani.exe`.

## Playing

```sh
make run                          # open the main menu
./build/debug/sokobani 4          # start at level 4
./build/debug/sokobani pack.xsb   # import levels from an XSB file and play them
```

Push every crate onto a goal marker. A crate turns green when it sits on a goal, and red when it is stuck where it can never reach one: in a corner, against a wall with no goal along it, or frozen against other boxes.

The **Gadgets** levels, the second tab of the level select, add new rules one at a time, and the first level of each says what it brings in:

| Tile | Rule |
| ---- | ---- |
| Ice | A box pushed onto ice slides on until a wall, a box or the end of the ice stops it. The player walks on ice without slipping. |
| Water | The player cannot wade. A box pushed in sinks and fills the water, leaving floor to walk and push across. |
| Plates and doors | Doors are open while every plate holds a box, and shut as soon as one is empty. Nothing can enter a shut door, but a box or the player already in the doorway can still leave. |
| Colored boxes | Red, blue and grey boxes only count on a goal of their own color; plain crates on plain goals. A small crate of the right color marks each colored goal. |
| Pulls | A level can grant a few pulls. Hold Shift (LT on a gamepad) and step away from a box to drag it along; on a touch screen, turn on the **Pull** button instead. The **PULLS** card shows how many are left. |
| Coins | Optional. The **COINS** card counts them, and the most you have picked up in one solution of a level is saved. |

The **Steelworks** levels, the third tab, add steel crates: dark crates with a cross that fill no goal. They are tools and obstacles. A steel crate never slides on ice, so parked there it stops the boxes that do; it cannot be pulled; it holds a plate down and sinks into water like any box, which spares a crate the trip.

| A Gadgets level                         | The solver clearing it               |
| --------------------------------------- | ------------------------------------ |
| ![A Gadgets level](docs/gadgets.png)    | ![Solver on Gadgets](docs/gadgets.gif) |

Levels with water or plates may hold more boxes than goals; the spares fill water or hold plates down. A spare box that gets stuck does not count as stuck as long as enough boxes of its color are left free. While you still have pulls, no box is marked stuck, since a pull can free almost any box. The window is resizable (minimum 800x600); the board scales to fit, and in a larger window or fullscreen the menus and the HUD scale up with it. Everything in the menus works with the mouse, the arrow keys and Enter, or a gamepad.

On a touch screen, such as a phone in the browser version, taps work like clicks: tap a cell to walk there, or a box to pick where to push it. Once you touch the screen, a D-pad appears for single steps (hold an arrow to keep walking), along with a **Pull** button in levels with pulls. While **Pull** is on, each step away from a box pulls it, until you turn it off or run out of pulls.

These are the default keys. The keys for moving, undo, redo, restart, changing level, hint, solve, instant moves, sound, zoom and reset view can be changed under **Settings > Keys**; the Ctrl shortcuts, mouse, F11, `?`/F1 and Esc stay fixed.

| Input                                | Action                                      |
| ------------------------------------ | ------------------------------------------- |
| arrows / `WASD` / `HJKL`             | move                                        |
| Shift + move                         | pull the box behind you, in levels with pulls |
| left click                           | walk to a cell, select a box, push it there |
| `U` / `Z` / Backspace / `Ctrl+Z`     | undo                                        |
| `Y` / `Ctrl+Shift+Z` / `Ctrl+R` / `Ctrl+Y` | redo                                  |
| mouse button 4 / 5                   | undo / redo                                 |
| `R`                                  | restart level                               |
| `N` / `P`, `]` / `[`                 | next / previous level                       |
| `Ctrl+]` / `Ctrl+[`                  | next / previous unsolved level              |
| `G`                                  | hint: show the next push                    |
| `Tab`                                | solve and play the solution (again to stop) |
| `I`                                  | toggle instant moves                        |
| `M`                                  | toggle sound                                |
| mouse wheel, `=` / `-`               | zoom in / out                               |
| right drag                           | pan                                         |
| `0`                                  | reset zoom and pan                          |
| `Ctrl+V` / drop a file               | import XSB levels                           |
| `Ctrl+C`                             | copy the current position as XSB            |
| Enter / Space                        | continue after a level                      |
| F11                                  | toggle fullscreen                           |
| `?` / F1                             | show or hide controls                       |
| Esc                                  | pause menu, or back out of a menu           |

| Gamepad                     | Action                               |
| --------------------------- | ------------------------------------ |
| D-pad / left stick          | move, or choose in menus             |
| LT + move                   | pull                                 |
| A                           | confirm in menus and dialogs         |
| B                           | undo, or back in menus               |
| X / Y                       | redo / hint                          |
| RT                          | solve                                |
| LB / RB                     | previous / next level                |
| Select                      | restart level                        |
| Start                       | pause                                |

| Mouse control                    | Solver                     |
| -------------------------------- | -------------------------- |
| ![Auto move](docs/auto_move.gif) | ![Solver](docs/solver.gif) |

The solver searches box pushes best-first with simple deadlock pruning. It handles small levels quickly and gives up on large ones after a fixed number of positions. It runs on a background thread, so the game keeps drawing while it thinks and `Tab` stops it at any time. A hint (`G`) runs the same search and shows only its first push. Hints do not stop a solution from being recorded.

### Settings

**Settings**, on the main menu and the pause menu, has two tabs. **General** sets the volume, sound on or off, animation speed, instant moves, box markers (a check on boxes on goals and a cross on stuck boxes, so neither relies on color) and fullscreen. **Keys** gives each action up to three keys: pick a slot and press a key, `Del` clears it, and binding a key that another action uses moves it. Esc, Enter, F1, F11 and `/` stay reserved for the menus. Settings are saved to `settings.txt` in the data folder, next to your progress.

### Progress and stars

Solving a level records your best move count and best push count, each kept separately, and the most coins you picked up. Pulls count as pushes. Stars rate your best push count against the level's par, the fewest pushes known for it: the solver works out a par the first time you solve a level, and if you beat it, your result becomes the new par.

| Stars | Pushes                                              |
| ----- | --------------------------------------------------- |
| 3     | at or under par                                     |
| 2     | within a quarter over par (at least 2 pushes over)  |
| 1     | anything more                                       |

A level finished with the solver's help (`Tab`) is not recorded; restart it to try on your own. The par of a level you solve for the first time is worked out in the background, and the dialog shows your stars once it is known. Progress is saved to `progress.txt` in the data folder: `~/.local/share/sokobani` on Linux (or `$XDG_DATA_HOME/sokobani`), `~/Library/Application Support/sokobani` on macOS, and `%APPDATA%\sokobani` on Windows. Delete it to start over. Levels are identified by their layout, so records follow a level whichever pack it is loaded from.

### Custom levels

Open **Custom levels** from the main menu to see the level files the game found. It looks for `.xsb`, `.sok` and `.txt` files in:

- `levels/` in the current directory. The repository ships `levels/examples.xsb`, which also documents the format.
- your user levels folder: `~/.local/share/sokobani/levels` on Linux (or `$XDG_DATA_HOME/sokobani/levels`), `~/Library/Application Support/sokobani/levels` on macOS, and `%APPDATA%\sokobani\levels` on Windows. **Open folder** creates and opens it.

Pick a file to load it as a pack; its levels get their own tab in the level select. **Open folder** opens the folder in your file manager in the background; if no file manager can be started, the folder's path is copied to the clipboard instead. A file can hold any number of levels in XSB notation, each up to 64 by 64 cells, and a `Title:` line before or after a board names the level. Besides the usual `#`, ` `, `.`, `$`, `*`, `@` and `+`, boards can use the Gadgets and Steelworks tiles:

| Character | Meaning |
| --------- | ------- |
| `R` `B` `G` | red, blue and grey box |
| `r` `b` `g` | goal for a red, blue or grey box |
| `S` | steel crate, which needs no goal |
| `=` | ice |
| `~` | water |
| `^` | pressure plate |
| `\|` | door |
| `o` | coin |

A `Pulls: N` line next to a board grants N pulls (up to 99). One character cannot show both a box or the player and a special floor under it, so a board can be followed by a `Floor:` line and a second grid of the same shape that gives the floor in those cells; `Ctrl+C` writes one when it is needed. `levels/examples.xsb` has examples of both. You can also paste levels with `Ctrl+V`, drop files onto the window, or pass a file on the command line. Loaded levels last for the session only, but your progress on them is saved, so it comes back when you load the same levels again.

## Credits

All art, the font and the sound effects are by [Kenney](https://kenney.nl) (CC0):

- Tiles, crates and the player character are from the [Sokoban pack](https://kenney.nl/assets/sokoban), in `assets/sprites/`.
- Buttons, panels and icons are from the [UI Pack](https://kenney.nl/assets/ui-pack), in `assets/ui/`, and the click sounds are from the same pack, in `assets/sounds/`.
- The interface fonts are Kenney Future and Kenney Future Narrow, from the same pack, in `assets/fonts/`.

All assets are embedded in the executable at build time.

## Testing

```sh
make test
make BUILD=sanitize test
make fuzz                 # fuzz the level, save and settings parsers (needs clang)
```

`make fuzz` runs each harness in `tests/fuzz/` for a minute; `FUZZ_TIME=<seconds>` changes that.

## Development

```sh
make format         # apply clang-format
make format-check   # verify formatting
make tidy           # run clang-tidy
make media          # re-record the screenshots and GIFs in docs/
make social-preview # render docs/social_preview.png and docs/favicon.png
make site           # assemble the GitHub Pages site into build/site
make help           # list targets and variables
```

`make media` builds the game with `CAPTURE=1`, which adds a `--capture SCRIPT` option that drives the game from a script of key presses and clicks and saves screenshots and GIFs. The scripts are generated by `tools/media/make_scripts.py`. It needs a display and the raylib that `make` downloads.

The project website lives in `site/`. `make site` copies it together with the game's fonts, sprites and UI images and the media in `docs/` into `build/site/`, and the Pages workflow deploys that on every push to `main`. `make social-preview` renders the repository's social preview image with the game's own assets.

## Installing

```sh
make BUILD=release
sudo make BUILD=release install           # installs to /usr/local/bin
make BUILD=release PREFIX=$HOME/.local install
```

## Project layout

```
src/            game logic, level list and solver (no raylib, unit tested)
src/frontend/   raylib frontend: widgets, menus and the play screen
assets/         fonts, sprites, UI images and sounds embedded into the executable
levels/         example level pack, scanned by the Custom levels screen
docs/           screenshots, recordings and the social preview image
site/           the GitHub Pages website
web/            the page and browser glue for the web build
tools/          capture support, media scripts and the social preview renderer
tests/          unit tests, the minimal test harness and fuzz tests
build/          build output (ignored)
.github/        CI workflow and issue/PR templates
```

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

MIT, see [LICENSE](LICENSE).
