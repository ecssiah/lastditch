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
| `1` `2` `3` | Menu pages: Judge, Rule, System |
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
