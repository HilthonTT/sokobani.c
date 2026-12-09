# Changelog

All notable changes to Sokobani are listed here. Versions follow the tags on
the [releases page](https://github.com/HilthonTT/sokobani.c/releases).

## [Unreleased]

## [1.1.0] - 2026-12-09

### Added

- A second built-in pack, Gadgets: 15 levels built around new mechanics.
  Ice makes a pushed box slide until something stops it. Water sinks a box
  and becomes floor. Pressure plates open doors while every plate holds a
  box. Red, blue and grey boxes only count on goals of their own color. A
  level can grant a few pulls (Shift or LT while moving). Coins can be
  picked up along the way, and the most picked up in one solution is saved.
  The solver, hints, deadlock warnings and par all understand every
  mechanic.
- A third built-in pack, Steelworks: 10 levels built around steel crates.
  A steel crate fills no goal, never slides on ice, cannot be pulled, and
  holds plates and fills water like any box, so it serves as an obstacle, a
  stopper on ice, a weight and a bridge. Level files write it as `S`.
- Levels now look different from chapter to chapter: each pack moves
  through a warehouse (concrete and red brick), a garden (grass and brown
  brick) and a quarry (sand and grey stone) ten levels at a time, using
  tiles from the sprite sheet that were not drawn before.
- Level files can use the new tiles (`R B G`, `r b g`, `=`, `~`, `^`, `|`,
  `o`), a `Pulls: N` line and a `Floor:` grid for the floor under boxes and
  the player. `levels/examples.xsb` documents them.
- A browser version, on the project website. Progress, settings and level
  files you open are kept in the browser.
- Touch controls: once the screen is touched, play shows a D-pad and, in
  levels with pulls, a Pull button that turns steps into pulls. The board
  makes room for them beside or below it.
- Fuzz tests for the level, progress and settings parsers (`make fuzz`),
  run in CI.

### Changed

- The progress file gains a coins column. Older progress files still load,
  but an older version of the game will not read a file this one saves.

- Par is now the fewest pushes that solve a level, so three stars means a
  perfect solution. Built-in levels have their par stored, and saved stars
  are re-rated against it. Imported levels get theirs from an exact search,
  falling back to the fast solver's result on levels too large to search
  fully.
- The solver solves far more custom levels, and faster: it pairs each box
  with its own goal when estimating the pushes left, and drops positions
  where a box is frozen off goal against walls and other boxes.
- Levels can be up to 64 by 64 cells, up from 40 by 24, so more levels from
  community collections load. A level that is still too large says what
  the limit is.
- If the solver cannot start a background thread, it now searches a few
  milliseconds per frame instead of freezing the game until it is done.

### Fixed

- Saving progress or settings can no longer lose the file. A save is
  flushed to disk and then replaces the old file in one step; on Windows,
  the old file used to be deleted first, so a crash at the wrong moment
  left neither.

## [1.0.1] - 2026-11-29

### Added

- Saved progress: your best moves and pushes for every solved level are kept
  between runs, and each solution earns up to three stars against the level's
  par.
- Hints (`G`): the solver points out the next box to push and which way.
- Deadlock warnings: a box that can no longer reach a goal turns red.
- A settings screen for volume, animation speed, instant moves, box markers,
  fullscreen and key rebinding, all saved between runs.
- Gamepad support, menus included.
- Sparks when a box lands on a goal, confetti when a level is solved, and a
  bump when you walk into a wall.

### Changed

- The solver runs on a background thread, so the game never freezes while
  it searches.
- Menus and the HUD scale up to fill large windows and fullscreen.
- Opening the levels folder no longer freezes the game while the file
  manager starts.

### Fixed

- Long level titles with accented or other non-ASCII characters no longer
  end in a broken character when shortened.
- The Solve button on the toolbar shows its own key after rebinding, and no
  empty key cap when Solve is unbound.
- A settings file from a later version is no longer read as this version's
  and saved over.
- The Windows build.

## [1.0.0] - 2026-11-28

First release.

- 30 built-in levels, each checked against the solver in the test suite.
- Keyboard and mouse play: click to walk, click a box to see where it can be
  pushed.
- Undo, redo, restart, zoom and pan.
- A push-based solver (`Tab`) that plays the solution back.
- XSB level import from a file, the clipboard, a dropped file or the
  command line, grouped into level packs with titles; XSB export with
  `Ctrl+C`.
- Main menu, level select and pause menu.
- Prebuilt binaries for Windows, Linux and macOS, built by GitHub Actions.

[Unreleased]: https://github.com/HilthonTT/sokobani.c/compare/v1.1.0...HEAD
[1.1.0]: https://github.com/HilthonTT/sokobani.c/compare/v1.0.1...v1.1.0
[1.0.1]: https://github.com/HilthonTT/sokobani.c/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/HilthonTT/sokobani.c/releases/tag/v1.0.0
