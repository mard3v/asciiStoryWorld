# asciiGame

An ASCII-roguelike research prototype where an LLM story director implicitly
negotiates between a target narrative arc and what the player actually does.
See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the design, the source
layout and where to add things, and [docs/MVP_PLAN.md](docs/MVP_PLAN.md) for
what is left to build.

## Build & run

Needs a C11 compiler and SDL2:

- Debian/Ubuntu: `sudo apt install build-essential libsdl2-dev`
- macOS: `xcode-select --install` and `brew install sdl2`

```
./run.sh                     # builds, opens the level editor on data/regions/start.txt
./run.sh --region other.txt  # edit another region file
make test                    # headless tests
```

Tiles, entities and spawn rules are spreadsheets in `data/registry/`
(edit the CSV, run `make`).

## Level editor

| Input | Action |
|---|---|
| click palette icon | choose base / cover / feature / entity |
| left click / drag on map | paint with the brush |
| Shift + left click | flood fill (terrain) |
| right click | pick the tile/entity under the cursor |
| `[` `]` | brush size |
| `B` / `C` / `F` / `E` (or the Show buttons) | show/hide the base, cover, feature and entity layers |
| `R` (or the dashed-box icon) | rectangle select: drag a box (or a 1-tile line), choose a terrain or entity brush (the "to"), right-click a palette tile to set "from" (or click the from button for any/none), then **Apply** (`A`) to swap from→to on that layer, or **Erase** (`Del` or Backspace) with the eraser's layer toggles. `Esc` deselects |
| `X` (or the eraser icon) | eraser; the toggles next to it choose which layers it clears (cover / feature / entity, any combination) |
| `T` | **Tools** panel: bands (any number), scatter, path (roads and rivers), exits, blob, ring, outline (areas, pools or the selection), building (shapes or drawn unions), partition, dress, mirror, ruin, maze, cave, connect, validate — set parameters, then use the map gesture. Terrain parameters: click the value, then a palette tile |
| `N` | noise panel with **Base / Cover / Feature** tabs (ground, then grass/snow/moss, then trees/cacti/boulders — each only where allowed) and a **Creatures** tab that spawns wildlife by trophic level from `data/registry/spawns.csv` |
| `Ctrl+Z` / `Ctrl+S` | undo / save (`Cmd` also works on macOS) |
| `:` or Enter | command line (same language as `docs/EDIT_COMMANDS.md`), e.g. `prop 24 24 name "Old Gardener"` |
| `P` / `F5` | play-test from the `@` spawn (Esc returns; changes discarded) |
| `Tab` | toggle tiles ↔ raw ASCII (what an LLM sees) |
| `G` / `F11` / `Esc` | grid / fullscreen / quit (on a Mac keyboard, function keys may need `fn`) |

## Command-line tools (no window)

```
build/asciigame --dump-legend [--json]   # the shared symbol table (for LLM prompts)
build/asciigame --print --region R.txt   # combined ASCII view of a region
build/asciigame --walkmap --region R.txt # passability grid ('.' passable, '#' blocked)
build/asciigame --validate --region R.txt # reachability / unreachable entities
sh tools/build_worlds.sh                 # build data/worlds/*.cmds -> *.txt
build/asciigame --apply CMDS.txt --region IN.txt --out OUT.txt   # run edit commands
build/asciigame --screenshot out.bmp [--play] [--ascii] --region R.txt
build/asciigame --check                  # validate the registry
build/asciigame --commands               # every edit command with its usage
```

## Credits

Tiles (all CC0, by Kenney, www.kenney.nl): *Roguelike/RPG pack* and *Roguelike
Caves & Dungeons* (terrain, buildings, furniture), *1-Bit Pack* (creatures,
items). Extra tiles are generated from their textures by `tools/build_sheets.py`.
Font: rendered from DejaVu Sans Mono (Bitstream Vera / DejaVu licence).
