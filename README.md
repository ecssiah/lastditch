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
| Scavenge | Go down the tower, no lower than the floor the judge sets, and carry server blocks back to the yard behind the temple. Deeper floors hold more valuable blocks that take longer to recover. |
| Trade | Economic agents carry server blocks to the trader on the platform, wait in line, and bring food and water back to the storage block. All other agents rest. |
| Develop | Raise a plating station in the yard behind the temple, recover metal plating from server blocks there, and put up buildings beside the temple. Agents scavenge for server blocks if the tribe has none, and rest once there is nothing left to build. |

Agents get hungry and thirsty slowly under every rule, and tired from working, and they
weaken as their lowest need runs out. Each tribe's platform has its own trading ship, which visits regularly, and
a message warns you when yours is close. Every tribe starts with two stacks of server
blocks on its platform, so it can trade with its first ship.

The Rule page also sets how many of your agents are Military, Religious and Economic.
Economic agents deal with the trader, and Military agents carry firearms (see
[Raiders](#raiders)).

## Raiders

The tower's floors are not empty. Unaffiliated raiders, after the same server parts
as the tribes, roam the floors below the roof, each keeping to its own floor, and attack
any tribe's agent they find there. The deeper the floor, the more raiders it holds
and the tougher they are, so the lower floors are the hardest to scavenge:

| Floor | Raiders | Level |
| --- | --- | --- |
| Just below the roof | 1 | 1 |
| Each floor further down | one more every second floor | one more per floor |
| The bottom floor | 8 | 16 |

Every floor's outer wall has two breaches, broken through on different sides. The
raiders come and go through them on hoverbikes of their own, so that every floor
keeps close to its number of them. Each raider stays on its floor for 8 to 16
minutes, then walks to a breach and waits there for a hoverbike to take it away.
Every 45 seconds a wave of hoverbikes brings new ones to each floor that is short, up
to two to a floor, and a newcomer is sent for
as soon as a raider decides to leave. A floor emptied by a fight fills back up over
a few waves, and a floor that holds too many sends the extra away.

A hoverbike is a small enclosed craft, its raider riding inside out of sight. It flies
in from the haze down the street in front of its breach, among the city's towers, at
the height of the floor it serves, then turns in off the street and hangs nose to the
breach while its rider gets out into the tower, or the one leaving gets in. Then it
backs out into the street, turns, and flies off down it, either way.

**Fighting.** The fighting is ranged. Fighters carry firearms that fire projectiles, and
everyone wears a personal shield. Each hit takes some of the shield's charge, and once
it has none left the next hit kills. A higher level means a firearm that hits harder and
truer, and a shield that takes more. Every Military agent is issued a firearm and shoots
at any raider it sees within range, wherever it is going. An agent with no firearm
runs instead: as soon as it sees a raider, or is shot, it drops what it is doing and
heads for the roof, where it rests 20 seconds before going back to work. Every agent and judge wears
a shield of the tribes' level. Your judge's shows its charge on the Judge page. A
raider goes after the first agent it sees, closes to range and stands and fights.

**Looting.** The dead lie where they fell with everything they had. Any agent, a
tribe's or a raider, takes what it can use from a body it sees: a firearm or shield
it lacks, or a better one than its own, and whatever the body carried that it has room
for. Hats and crowns stay with the dead.

For now judges are not fought, and the raiders do not yet take server blocks away.

## The temple and the yard

Each temple has three storeys, each smaller than the one below, which leaves a patio around
every upper storey. Two ladders inside each storey lead up to the next one. The temple is holy
ground and nobody works there. Stash piles, the plating station and the storage block stand
in the yard behind it, near the trading platform, on either side of the main path.

## Developing

Nobody orders an agent to build anything: under the Develop rule each agent looks at what
its tribe still lacks and sees to it. The other judges build the same way: whenever their
stores are full, and for a set share of their time while they are short.

1. **Plating station.** Agents work two server blocks into a station in the yard.
2. **Metal plating.** Agents carry server blocks to the station, which gives 128 plating
   per server component: 384 from the cheapest server block, about two rooms' worth. The
   blocks of the two floors just below the roof are enough to raise sizeable buildings.
3. **Buildings that grow.** A tribe raises its buildings a room or a hallway at a time,
   each built on to what already stands. Nobody plans them: the agent choosing what to
   build next grows its tribe's buildings from the rooms it has in sight, and only looks
   further when none of those will take anything more.
   - A tribe's first room starts a building on the roof, and its next rooms are built on
     to it, each with a doorway into the one before. Some rooms built on to a building are
     wings instead, standing a short gap apart, which a hallway soon joins to it.
   - After that it chooses at random between another room on the roof, built on to one
     there; a room on the roof of a room; a hallway between two rooms that face each
     other across a gap; and a room on its own somewhere else, the start of a new
     building.

Agents build in vertical slices. An agent collects the plating for one whole slice at the
station, carries it in its inventory to the site with its hands free, and builds the slice
up block by block. It never starts one it does not have the plating for. For a block of
floor it takes enough plating for up to 16 blocks, and lays them one after another before
it goes back. Every storey has the same height as a tower floor: five open cells, with the
sixth being the slab that is the floor of the next level.

| Slice | Parts | When |
| --- | --- | --- |
| Doorway | none | First, cut through the wall of the room a new room or hallway opens into |
| Floor block | 1 | First too, where a room or hallway reaches out over the air |
| Wall | 5, or 2 over a door | Next, all the walls |
| Ladder | 8 | Next, up through the opening in the roof |
| Roof block | 1 | Last, laid outward from the ladder by agents standing on the roof |

**Rooms.** A room is 6 to 9 cells a side, walls included, with a door out, a ladder up and a
roof that can be walked on once the ladder is in. Every corner of every room is the tribe's
corner post, from floor to ceiling. A room on a room's roof keeps to the floor plan below,
as a building does: most often it covers the room below exactly and is reached by that
room's ladder; sometimes it stops two or three cells short of one side, leaving a patio
there with a door out on to it; and rarely it reaches a cell or two past one side, over
the air. Rooms keep to their tribe's quarter of the roof, off its temple, yard, station and
store and off the smooth paved path 6 cells wide that runs down the middle of it, from the
elevator's shaft past the temple, and the tallest reach eleven floors above the roof.

**Hallways.** A hallway is a passage as wide and as high as a door, two cells by three,
between two walls and under a ceiling, straight from one room to another of the same
floor that faces it across a gap of up to fourteen cells, through doorways cut into both. On the roof it extends a building; higher up it is a
skywalk, its floor laid out over the air.

**Room between buildings.** Like the crowns of trees in a forest, every building keeps
three cells clear around itself, at every height, of every other building, even its own
tribe's, unless a hallway joins the two, which makes them one. Nothing built on the roof
may cut any part of the roof off, and nothing built higher up any part of a roof it
stands on.

Agents spawn, rest and eat as before, but needs are generous for now: a full
stomach lasts 40 minutes and full water 30.

Rooms and hallways show the tribe's insignia here and there, and every room's corners its
corner post. Each block keeps the insignia or the corner post it was built with: saving a
new one starts a new generation for what is built from then on, and what already stands
stays as it is. The two totems in front of the temple always show the
current design. Generations last for the game, as the buildings do, and a tribe has up to
16 of them. After that, each new design replaces the last generation.

## Designing for your tribe

The Design page of the menu is where you shape how your tribe looks. Each design has
one purpose, which the editor shows while you work:

| Design | Editor | What the tribe does with it |
| --- | --- | --- |
| Judge's Crown | 3D: voxels on the head of a figure of your tribe | Your judge wears it. |
| Military Cap, Merchant's Cap, Head Wrap | 3D, as the crown | Your Military, Economic and Religious agents wear them. |
| Tribal Insignia | 2D: a 64 x 64 pixel block face | It is carved into the two totems in front of your temple and set into the buildings your agents put up. |
| Corner Post | 2D: a 64 x 64 pixel block face | Your agents set it at every corner of every room they build, a floor high. Each tribe's starts as a fluted column with its colors. |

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

## Time

A day and night passes in 10 minutes of play, from an overcast morning to a dim night. The
world counts its time in a calendar of its own:

| Unit | Length |
| --- | --- |
| Day | 24 hours of 60 minutes of 60 seconds |
| Week | 8 days |
| Month | 4 weeks: 32 days, so every month starts a week |
| Year | 13 months, then the New Year Month: 1 day, 2 in every 4th year, outside the weeks |

The months and the days of the week have placeholder names for now. A game begins at 07:00
on the first day of Year 1.

The Time page of the menu shows the date and fast forwards to a time you pick: set the year,
month, day and hour of the target and press Fast Forward. The world runs ahead without being
drawn, as fast as the machine allows (a short jump takes at least 2 seconds, so it can be
followed), and a plain screen shows the time now, the target, the speed and what is left.
`Tab` stops the run wherever it is. Either way the world is drawn again as it now stands.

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
| `Tab` | Open or close the menu; stop a fast forward run |
| `1` `2` `3` `4` `5` | Menu pages: Judge, Rule, Design, Time, System |
| Left click | Press a menu button, or a tab to go to its page |
| `F` | Switch between the judge and a free-flying camera |
| `~` | Show or hide the debug text and lines |
| `E` / `Q` | Climb up / down a ladder you are touching; fly up / down (free camera) |

## Debug commands

In debug mode (`~`), `Enter` opens the command line. Besides `set <option> 0|1`, `list`
and `time <share of the day>`, it spawns things where the crosshair at the middle of the
screen points, so that units can be set against each other without waiting for them to
meet in play:

| Command | What it puts down |
| --- | --- |
| `spawn block <name>` | Any block, by name (`server3`, `metal1`, ...), in the empty cell in front of the block you look at |
| `spawn station storage\|plating` | A station: the storage block or a plating station |
| `spawn agent <nation> [military\|religious\|economic] [free]` | An agent of `bear`, `eagle`, `lion` or `wolf`, standing where you look, facing you |
| `spawn raider [level] [free]` | A raider of the given level, or of the floor's; it keeps to that floor |
| `spawn hoverbike` | A new raider riding in on a hoverbike to the breach nearest where you look, on that floor |

In debug mode an orange box marks every breach in the outer walls, and a white box
marks every hoverbike in flight, with a line to the breach it is flying to or from;
`set breaches 0` hides them. Hoverbikes come and go below the roof, down the streets
beside the tower at the height of the floor they serve, so they are seen best from the
free camera (`set flying 1`) outside the tower.

A spawned agent or raider holds its ground: it goes nowhere, watches every way, fights
whatever enemy comes in range from where it stands, and never flees. Add `free` for one
that goes about its business like any other. A station is only its block for now: what a
storage block or plating station does is still tied to the one in each nation's yard.

## Documentation

| Document | Contents |
| --- | --- |
| [build.md](build.md) | How the project is built and tested. |
| [docs/data_model.md](docs/data_model.md) | How the simulation's data is organised: tables, keys, indexes, reference tables and the systems that work on them. |
| [docs/documentation_standard.md](docs/documentation_standard.md) | The rules every source comment follows. |
