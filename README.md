# Last Ditch
The Garden of Civilization

![Wolf](assets/textures/block/symbol_wolf.png) ![Eagle](assets/textures/block/symbol_eagle.png) ![Bear](assets/textures/block/symbol_bear.png) ![Lion](assets/textures/block/symbol_lion.png)

## The game

Four judges rule four tribes on top of a tower. You are the judge of the Lion
tribe. The Bear, Eagle and Wolf judges rule for themselves.

From the Rule page of the menu, a judge puts their whole tribe under one rule at a time:

| Rule | What the agents do |
| --- | --- |
| Rest | Wander near the temple, recover, and eat and drink from the storage block. |
| Scavenge | Go down the tower, no lower than the floor the judge sets, and carry server blocks home. Deeper floors hold more valuable blocks that take longer to recover. |
| Trade | Economic agents carry server blocks to the trader on the platform, wait in line, and bring food and water back to the storage block. All other agents rest. |

Agents get hungry and thirsty under every rule, and tired from working, and they weaken
as their lowest need runs out. Each tribe's platform has its own trading ship, which visits regularly, and
a message warns you when yours is close. Every tribe starts with two stacks of server
blocks on its platform, so it can trade with its first ship.

The Rule page also sets how many of your agents are Military, Religious and Economic.
Only the Economic role does anything different so far.

## Designing for your tribe

The Design page of the menu is where you shape how your tribe looks. Each design has
one purpose, which the editor shows while you work:

| Design | Editor | What the tribe does with it |
| --- | --- | --- |
| Judge's Crown | 3D: voxels on the head of a figure of your tribe | Your judge wears it. |
| Military Cap, Merchant's Cap, Head Wrap | 3D, as the crown | Your Military, Economic and Religious agents wear them. |
| Tribal Insignia | 2D: a 64 x 64 pixel block face | It is carved into the two totems in front of your temple. |

A voxel or a pixel in the editor is the same size as a pixel of every block texture
and model in the world. Each design starts from your tribe's template. You can start
over from the template at any time, and nothing changes in the world until you
**Save**. Your designs belong to your tribe alone: the other tribes keep their own
crown and hats. Saved designs, and the palette you mix, are kept in your own directory and
are back the next time you play.

| Input (editor) | Action |
| --- | --- |
| Left click a swatch | Choose a color |
| Drag in the Mix square and hue bar | Change the color in hand, and the swatch it came from |
| Reset Colors | Put the palette back to its original colors |
| Undo / Redo, `Cmd`/`Ctrl`+`Z` / `Cmd`/`Ctrl`+`Shift`+`Z` or `Cmd`/`Ctrl`+`Y` | Step back and forward through your changes; a whole stroke is one step |
| Paint / Pick / Fill | What a left click does: add a voxel or paint a pixel / take the color of what you point at / give the color to what you point at and everything of its color joined to it |
| Left click | Use the tool; in 2D, Paint also paints as you drag |
| Right click (3D) | Erase the voxel you point at |
| Right drag or `W` `A` `S` `D` | Turn the figure (3D); a right press that moves erases nothing |
| Mouse wheel | Zoom (3D) |
| `Tab` or Back | Leave the editor without saving |

## Building

Last Ditch is written in C99. On Debian, install the dependencies listed
in [the build guide](build.md#debian-development-with-gnu-make), then run:

```sh
make -j
make check
./build/lastditch
```

The [build guide](build.md) also covers macOS, reference tables and shaders.

## Editor navigation

To generate an Emacs tag table, run this from the repository root:

```sh
find src tests data -type f \( -name '*.c' -o -name '*.h' \) | etags -o TAGS -
```

Open `TAGS` with `M-x visit-tags-table`.

## Controls

| Input | Action |
| --- | --- |
| `W` `A` `S` `D` | Move |
| Mouse | Look |
| `Space` | Jump |
| `Tab` | Open or close the menu |
| `1` `2` `3` `4` | Menu pages: Judge, Rule, System, Design |
| Left click | Press a menu button |
| `F` | Switch between the judge and a free-flying camera |
| `~` | Show or hide the debug text and lines |
| `E` / `Q` | Climb up / down a ladder you are touching; fly up / down (free camera) |
| `Esc` | Quit |

## Documentation

| Document | Contents |
| --- | --- |
| [build.md](build.md) | How the project is built and tested. |
| [docs/data_model.md](docs/data_model.md) | How the simulation's data is organised: tables, keys, indexes, reference tables and the systems that work on them. |
| [docs/documentation_standard.md](docs/documentation_standard.md) | The rules every source comment follows. |
