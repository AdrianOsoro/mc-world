# The engine

Our own 3D game engine, in C++23 and GLSL, and the reason for this repository. Games made with it get repositories of their own. The replica of
Melbourne is only its largest test world, and one small part alone knows of it (`adapter/`). It needs nothing but the standard library, except for the window and the graphics card: those
use SDL3, and everything else is built and tested without it.

**New here? [READING.md](READING.md) is one page on where to start and in which order to read the code.**

What the engine shall become is in [OBJECTIVES.md](OBJECTIVES.md). What is built when, and why the core looks as it does, is in [ROADMAP.md](ROADMAP.md).

## Try it in the test world: walk and fly through Melbourne

One command, from the folder of the project:

```bash
scripts/fly.sh
```

The first time it takes about five minutes: it fetches two small packages from Fedora (nothing is installed, no password is
needed; they lie in `build/packages`), builds the program, and makes 36 regions, 3 km by 3 km round the middle of the city, from the map.
After that it starts at once.

| Keys | |
|---|---|
| Mouse, or arrow keys | look round |
| W A S D | walk forward, left, back, right |
| Space, left Ctrl | jump, crouch; in flight and in water up and down |
| Shift | run, or fly four times as fast |
| F | fly, and back to walking |
| Left mouse button | take away what you look at (hold it for a moment) |
| Right mouse button, or E | put down what you hold; open and shut a door |
| Middle mouse button | take the same kind in hand |
| Wheel, or 1 to 9 | choose from the row |
| F3 | live numbers: frames a second, draw calls, memory, how busy the threads are, and what land is on its way |
| F8 | writes what every thread did in the last ten seconds |
| F4 | fewer pixels, then enlarged: 100, 77, 67, 59, 50 %, automatic (see F3) |
| F6 | the borders of regions (blue) and sections (green), what is still loading (orange), and your body (white) with what it touches (red) |
| F11, or Alt and Enter | full screen and back |
| Esc | the menu, and back to the game |

What the keys and buttons do can be changed in the menu: Settings, Keys. The wheel, the sticks and 1 to 9 stay as they are, and
Esc always leads to the menu.

It begins with a menu: arrows, Enter and Esc, or the mouse, or a gamepad (cross, A, B). There are the settings too: how far one
sees, sharpness (as F4), the mouse, full screen, whether pictures wait for the screen's beat ("No tearing") and how many there
may be in a second. They are kept in `~/.config/victoria/settings.txt`, or where
`$XDG_CONFIG_HOME` says; the file is plain text, and without it everything is as usual. While playing, the keys stand on the
left until each was used once.

Each world is saved by itself every few seconds, and when you leave it or quit. A world is a folder in
`~/.local/share/victoria/worlds`, or where `$XDG_DATA_HOME` says, with only what you changed; the regions from the map are
never written to. So all worlds begin as the same city.

A gamepad works too: left stick to walk, right stick to look, A to jump, B to crouch, Y to fly, Start for the menu, right trigger to take, left trigger to put down, shoulders to choose, the left stick pressed to run.
If it is slow on a very fine screen, press F4, or start with `scripts/fly.sh --sharp auto` or `--sharp 0.67`; `--smooth 4`
draws without soft shade and mirrors, which is quicker too, and `--smooth 1` also leaves edges rough. `--view 1000` sees less far, and `--from X,Y,Z,TO_X,Y,Z` starts elsewhere,
and `--through-walls` flies without a body that walls could stop. Where the regions end there is a wall, and a line says so.

## The parts

Read them in this order. Each part may use only the parts above it (and `tests/layers.cmake` fails if one does otherwise).

| Folder | What it does |
|---|---|
| `base/` | For any program: whole-number places (`ints`), vectors (`maths`), bytes and checksums (`bytes`), files (`files`), numbers that are never valid again once given back (`handles`), the best way through anything that has places and steps (`search`) and leaving out its needless corners (`shortcuts`), work on all threads, and jobs that wait for others (`jobs`), work beside the frames (`errands`), files that survive a power cut (`sealed_file`), timing (`timing`), when the next frame begins and how far the world moves in it (`frame_pace`), what every thread did (`profiler`), names of threads (`thread_name`), the log (`log`; inside it `log_ring`, where lines wait, and `log_end`, the last words after a crash) and checks for our own mistakes (`must`). Knows nothing of cells. |
| `measure/` | `heap_count`: how often each thread asks the heap for memory. `heap_places`: which functions do. Only in programs that want it. |
| `voxel/` | Worlds made of cells. `section`: 32 x 32 x 32 cells, packed. `region_file`: the file format. `looks`: how each kind of cell looks. `mesh`: cells to rectangles. `cell_map`: what is in one cell, without unpacking. `names`: one number for each name in the whole world. |
| `change/` | `changes`: the world changes only by a list of plain changes, and what follows from them by the game's rules. `world_save`: what differs from the region files, kept safe on the disk; inside it `difference` (what differs, and how it goes back into the land) and `changes_file` (the format of the file). `saved_worlds`: the list of saves. |
| `physics/` | `solids`: which cells stop a body. `bodies`: boxes that fall, slide, float and climb steps. `walker`: someone who walks, and the `Player` whose eyes one looks through. `ray`: which cell and side someone looks at. |
| `ways/` | Finding a way, the first part of what creatures think with, here for worlds of cells. `cell_steps`: where legs get to from a cell. `way`: a way through the cells, and how to walk it. `far_cube`, `far_map`: long ways, from cube to cube. `way_requests`: ways for many at once with a limit for each step. `journey`: someone who goes somewhere and plans again when the land has changed. |
| `minds/` | What creatures think with in any kind of game; it knows no world. `keep_apart`: many who walk about without running into each other (ORCA). `senses`: whom they see and hear, how sure they are and what they remember. `choices`: what they do next, as a text says it. `squares`: who is near whom. |
| `rigid/` | Rigid bodies for any kind of game; it knows nothing of blocks. `shapes/` knows only itself, `world/` the shapes, and all others these two; `people/` also the water in `effects/`. |
| `rigid/shapes/` | Geometry alone. `touch` and `capsule`: where two solids touch. `ground`: land of any triangles, such as hills, roads and bridges. `on_way`: what something fast touches within a step. `ray`: where a line or a ball that flies meets a solid. `weight`: how heavy it is. |
| `rigid/world/` | `world`: boxes, balls and capsules that fall, slide, roll, tumble and rest, also several that move as one body. `joint`: ball joints, hinges, sliders, welds and ropes, with limits, motors and springs. `box_tree` and `box_row`: who is near whom, without asking everybody. |
| `rigid/people/` | `walker`: someone who walks over all that, up steps and along walls, crouches, climbs ladders, swims, and rides on lifts and turntables. `way_map`: how they find their way, and `way_queue`: many who want one at once. `doll`: people who fall, made of sixteen bones. |
| `rigid/vehicles/` | `car`: anything on wheels, with `tyre` (how hard one holds the road) and `gearbox` (the motor and its gears). |
| `rigid/soft/` | `soft_body`: cloth, nets and jelly, with ready `soft_plans`. |
| `rigid/breaking/` | `breakable`: things of many parts that tear where they bear too much, with `break_plans` for beams and joints, `stress` (what every seam bears) and `block_solver` (its equations). |
| `rigid/effects/` | `zones`: places that notice who comes and goes, for doors, finish lines and pits. `explosion`: a blast that pushes all it can see. `pool`: water in which they float, sink and are carried off. `knocks`: what struck what, for sounds. |
| `animation/` | Bones and how they move, for people, animals and machines. `skeleton`: which bone hangs on which. `clip`: a recorded movement, packed. `blend`: several made into one. `acting`: what a character does now and what next, by states and ways between them. `limb`: a foot onto a step, a hand to a handle, and all feet onto whatever ground is there. `clip_file`: bones and clips in a file. It draws nothing. |
| `sound/` | What is heard. `mixer`: plays sounds at places in the world, nearer or farther, behind walls, on buses for effects, voices and music; `voices` is its half on the sound's own thread, which never waits. `stream`: music from the disk while it plays. `echo`: how a room answers. `made`: knocks, bangs and motors from sums, for whoever has no recordings. `sound`: one sound, and WAV files. It knows no loudspeaker; that is `card/loudspeaker`. |
| `hands/` | What a player does to the cell they look at: `hands` (take, place, pick, open, the row of nine) and `hand_table` (what is possible with each kind, filled in by the game). It only says which cells should change. |
| `things/` | Everything that is not a cell (what others call an ECS): `things` keeps plain data of any kind in tables, `motion` where they are, how they are turned and where they were a step ago, `family` what hangs on what, `near` who is near whom, `systems` what a game does to them in each step, side by side where that is safe, `events` what has happened, `description` what a struct consists of, `prefab` things made as a text says. It knows no cells. |
| `creatures/` | Things that walk by themselves on the player's legs: `crowd` (nobody passes through anybody) and `creatures` (come, walk, go). |
| `view/` | What to draw: `camera`, `flight` (looking round and flying), `daylight` (sun, sky, haze and the colours of light, all from one reckoning), `material` (what a surface is made of), `surface` (how much light a rough, smooth or metal surface throws back), `sun_view` (what the sun sees: where its shadow maps lie and when each is drawn anew), `water` (what a game says of its waters, and their waves), `puff` (smoke, fire and sparks), `blast` (how an explosion looks), `soft_look` (a fine surface over what bends), `auto_share` (how many pixels the card can manage), and `levels` (five levels of detail, all in memory at once, for tools), `world_loader` (the same round a moving player, for games; nine files, and `world_loader_parts.hpp` says what each does), `loaded_land` (that same land to walk on), `land_changes` (changing it while someone looks). |
| `render/` | What a picture shows, for games of any kind; of `view/` it uses only headers without cells. `snapshot`: all things, lamps, smoke and water of one moment, copied out of the game, with places in the world as doubles; several threads can fill it (`add_block`). `snapshot_parts`: what a module adds to it, such as land of cells, and one that the renderer does not take is an error. `surface_book`: one material for all things that look the same, forgotten when nobody wears it. `order`: in which order they are drawn, whichever way they were added. `from_eye`: from the world to what the card needs. `surface_material`, `view` (one look at a snapshot), `ids`, and `renderer`, the interface that the card fulfils (`card/card_renderer`). Shapes made ready for a card: `levels_of_detail` and `simpler` (levels with fewer triangles; inside it `joined`, `collapse` and `nearest`), `packed_corner` (28 bytes, as the card has them) and `cache_order`. |
| `cells/` | How worlds made of cells come into a `Snapshot`: `cells_shown` (the pieces of land, and what throws shadows), `cell_store` (the interface of whoever keeps their meshes on the card) and `owned_cell_mesh` (a mesh that is forgotten by itself). Nothing on the card fulfils it yet: until then `card_painter` draws cells, and is told so by `Painter`. |
| `scene/` | `scene`: things in a file that people can read, each with an id, a name and a model that stay the same from file to file, and from there into a `Snapshot`. It knows no renderer and no glTF: what the path of a model means it asks the game. |
| `still/` | True pictures, slowly and without a graphics card: `trace` follows light from the eye through the scene, `scatter` says what a surface does with it (`tiny_mirrors`: how the rough ones mirror), `sources` picks one of many lamps, `beyond` is sun, sky and air, `world` a scene as triangles, `film` turns light into a picture. `still_renderer` takes the same snapshots as the card's; in `cells/`, `still_painter` is told what a painter is told. |
| `platform/` | `screen`: the line behind which the window and the graphics card sit, only an interface. It is `painter` and `window` together with the meshes of cells; who draws without cells includes those two. `actions`: what the player wants, in the game and in a menu, without a word about keys. `action_table`: how a game names its own actions, checked when compiling. `bindings`: which key does what, as plain data and as text for a file. `stick`: what a push of a gamepad's stick means. |
| `draw/` | `software_painter`: draws without a graphics card, for pictures and tests. `flat`: boxes and text on top of a picture. `letters`: how each letter looks. |
| `menu/` | `menu`: pages with entries, as plain data; keys go in, wishes come out. `game_menu`: the pages of the game. `settings`: what the player has set, and its file. `hud`: the cross, the row, messages and keys while playing. |
| `card/` | `card_painter`: draws worlds of cells with the graphics card, and `card_renderer`: draws snapshots (`render/`) of any game. Both use `card_parts`, which makes a picture in this order: `draw_lists` (what is to be drawn), `draw_world` (land, models, sky, water, glass; `debug_lines` among them) and `finish_picture` (from light to colours, and the menu on top). `view_state`: what belongs to one view of the world, such as its pictures, its shadows and what is placed in it. `clouds`: the map of the clouds, drawn once in small pieces between the first pictures. `glow`: round what is very bright. `shadows`: draws the shadow maps of the sun. `water`: rivers and lakes. `puffs`: smoke, fire and sparks. `enlarger`: makes a picture with fewer pixels larger. `fsr1/`: AMD's two files for that, unchanged. `sdl_window`: the window. `sdl_input`: keyboard, mouse, gamepad. `shaders/`: the programs that run on the card. Beside `panel/` the only folder that knows SDL. |
| `panel/` | Knobs for developers' tools, over the picture: sliders, ticks, colours. Made with Dear ImGui 1.93.1 (`imgui/`, MIT, unchanged), which no other folder knows. A tool asks for it with `AppRules::panel` and says through `platform/knobs.hpp` what can be turned; a finished game has nothing of it. |
| `app/` | What every game would otherwise write again: `game` (what a game is to the engine), `loop` (the order of a frame), `run` (opens card and window, catches errors, closes all). The only part that nothing else in the engine may use. |
| `adapter/replica` | The only file that knows `src/`: regions of Victoria in and out, colours and shapes of Minecraft's blocks, and what follows when one of them changes (`replica_rules`). |
| `tools/` | `engine_export` (map to region files), `engine_convert` (a glTF model to the engine's own `.shape` file), `engine_bench` (times), `engine_look` (pictures), `engine_anatomy` (where the triangles come from), `engine_walk` (plays a written walk and checks it), `engine_walk_bench` (cells, rays, crowds), `engine_play` (the game in its window; `--list` plays a written list, see `plays/`), `engine_lab` (small worlds that each show one thing, see below), `engine_view_model` (one model or scene by itself, see below), `engine_detail_bench` (simpler levels of a model), `engine_far_bench` (what a street of cars costs, near by and far away), `engine_card_bench` (times of the graphics card), `engine_card_look` (pictures from the graphics card, from any place; with `card_clock` also what each part of a picture costs it), `engine_change_bench` (how soon a change is seen), `engine_save_bench` and `engine_save_copy_bench` (what saving costs the frames). |

The way of a picture: region file -> `PackedSection` -> `Mesher` -> `Mesh` at five levels -> `choose_sections` -> `Painter`.

## A game of your own

The city is only the largest game on this engine. A small one, in a repository of its own, is `tests/foreign`: one file for the build and
one for the game. It writes a class with these functions, and calls `engine::run()` from its `main()`:

| Function | When | What for |
|---|---|---|
| constructor | once, when card and window are there | opens what the game needs. It gets the `Host`: painter, window, threads |
| `frame` | once for each picture | menus, turning the head, loading, saving |
| `ready` | before each step | false while the world stands still. What is pressed meanwhile is dropped |
| `step` | every 1/60 s of the world, 0 to 8 times for a picture | moves the world on. `Host::go_at(0.1)` is slow motion: the same steps, only later |
| `draw` | once for each picture | puts into a `Picture` what is to be seen. The engine draws it |
| `close` | when someone closes the window | false: not yet |
| destructor | in the end, also after an error | saves |

So a game moves as far on a slow computer as on a fast one, a short press is never lost, and after an error the world can still be saved.
Two rules that the compiler cannot check:

- **`host.jobs()` belongs to the frame's own thread.** Work beside the frames goes to `host.errands()`, and an errand never uses the jobs.
- **What an errand uses must outlive the errands**, and they end after the game. So the errand holds a `shared_ptr` to it, or the game's
  destructor waits for the errand, or `main()` makes it before `run()`, as the city does with its regions.

Full screen, sharpness, frame limits, F8 (`traces`) and a log (`logs`, a folder) come with it. Without such folders the game runs all the same.

```cmake
include(FetchContent)
FetchContent_Declare(engine GIT_REPOSITORY https://github.com/AdrianOsoro/cpp-3d-engine GIT_TAG a-tag GIT_SHALLOW ON SOURCE_SUBDIR engine)
FetchContent_MakeAvailable(engine)
target_link_libraries(my_game PRIVATE engine_app)
```

What a program can link, each with all that it needs:

| Library | What is in it |
|---|---|
| `engine_core` | `base`, `animation`, `sound`, `minds`, `things`: for a game of any kind. No cells, no window |
| `engine_rigid` | `rigid`, on `engine_core` alone. A server or a tool that only reckons needs no more than these two (`engine_core_alone_test`) |
| `engine_render` | `render` and what of `view` knows no cells, on `engine_core` alone: what a picture shows |
| `engine_card_core` | `CardRenderer`, on those and SDL: the graphics card for games without cells (`engine_card_alone_test`) |
| `engine_scene` | `scene`, on `engine_core` and `engine_render`: things in files, and from there into a picture |
| `engine_still_core` | `still` without `still/cells`, on `engine_render`: true pictures of snapshots, without a graphics card |
| `engine_still_cells` | `StillPainter`, on that and `engine`: the same for worlds of cells |
| `engine` | all the rest that needs no graphics card: cells, and what is to be drawn |
| `engine_card`, `engine_app` | the graphics card with the window, and the whole frame round a game |

`measure` is in none of them, for it takes the place of `new` and `delete`.

A game without cells draws like this, with `engine_card_core` alone:

```cpp
std::string why;
const std::unique_ptr<Card> card = Card::open(Desktop::none, why);  // none, and why, if there is no graphics card
CardRenderer renderer(*card);
const MeshId round = renderer.keep(ball(32));
const MaterialId red = renderer.keep(SurfaceMaterial{.surface = {.red = 0.8F, .green = 0.02F, .blue = 0.02F, .rough = 0.4F}});

Snapshot snapshot;  // for each picture: clear() it, add what there is, draw
snapshot.add({.at = {0, 1, 0}, .mesh = round, .material = red});
const View view{.camera = Camera::looking({0, 1, 4}, {0, 1, 0}, 50, 320, 200), .width = 320, .height = 200};
renderer.draw(snapshot, std::array{view});
const std::vector<std::uint8_t> picture = renderer.rgb(view.id);  // three bytes a pixel
```

What moves gets an `InstanceId`, and smoothing over time then knows where it was, also when it gets another mesh. `card/card_renderer.hpp` says more. The window
of a game (`SdlWindow`) still shows only what a `CardPainter` draws; `card/view_window` is a small one for viewers and tools.

`GIT_SHALLOW` saves fetching the whole past, but CMake can do it for tags and branches only. With a commit, leave it out. A copy on the
disk goes too: `add_subdirectory(../cpp-3d-engine/engine engine)`. SDL3 and glslc come from the system, or from `-DENGINE_PACKAGES=FOLDER`,
where `scripts/get-engine-packages.sh` has unpacked them. Build with `-DCMAKE_BUILD_TYPE=Release`, or all will be slow. For what you give to others add
`-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON`, and do not use `-march=native`; here the preset `ship` does both. Compiler and switches must
be the same for the engine and the game, which this way they are.

**Who owns the cells.** A `CellMap` copies no cells. It only points into the bytes of the `PackedSection`s it was given, so whoever fills the
map keeps these for as long as the map is asked, for instance as a member beside it:

```cpp
class MyWorld {
    std::vector<engine::PackedSection> sections_;  // the bytes. Before the map, so that they go after it
    engine::CellMap cells_;                        // points into them
};
```

If they are gone, the map still answers, with rubbish: now and then a wall in empty air. A debug build ends at once and says where
(AddressSanitizer). `tools/lab/yard.hpp` is a whole small world of this kind; in the city the `WorldLoader` owns them.

## The lab

```bash
scripts/lab.sh
```

builds and starts a program with small worlds that each show one thing the engine can do. It needs no map and no city. On the screen stands
what to look at and which key does what: a number chooses the scene (1 and then 2 is the twelfth), N or the wheel goes to the next, P stands still, O makes one step, comma and full stop make time go slower and faster, R begins again, Tab shows knobs
for the sun and for what the scene offers, and with a tick a curve of the last frames and how threads, card and memory are doing (`app/live_numbers`, for any tool with a panel), C takes part where there is something to drive, F1 shows all keys. A new scene is one
file in `tools/lab`; `scene.hpp` says how. A test (`engine_lab_scenes_1` to `_4`, side by side) plays each of them three times, once with one thread. In every step it asks
the scene whether its promise holds, and in the end state and picture have to be the same, and like the picture in
`tests/pictures` that a person once found right; `ENGINE_APPROVE=yes cmake --build build --target engine_lab_approve` makes these anew, and without the first word it does nothing. Those were made on one computer; another graphics card may need more tolerance.

**A model of your own.** Export it from Blender (File, Export, glTF 2.0) and show it:

```bash
scripts/lab.sh --model chair.glb
```

The script converts it with `engine_convert`, which says what it leaves out, and the lab shows it as large as it is, turning slowly, beside a post as high as
a person. Colours with their pictures (PNG or JPEG), metal, roughness, bumps and light of its own are there, and so are bones and movements: the lab plays them one after another. In the lab a surface is as much metal
as its picture says on average, and glows as much as its picture of light does on average: a small screen on a dark thing is a faint glow all over. The viewer, and a game that hands over `SurfaceMaterial::maps`, draw all this point by point, shade too.
`tests/models/lamp.gltf`, `crate.gltf`, `chair.glb`, `chest.glb` and `person.glb` are five to try; Blender made the last three, by the scripts beside them. A `.shape` of an older version has to be converted anew, and the error says so and how; since packed pictures it is version 8. Beside what is drawn the file keeps the things of the original, with their names, what hangs from what, and which mesh each shows (`ShapeModel::nodes`, `piece_of()`).
Glass comes along too (glTF's transmission, or a colour that is partly clear), and clear varnish as on a car. Panes are drawn from far to near, each thing as a whole, and throw no shadow. A pane has two surfaces, so straight on it mirrors 7.7 % of the light, however clear it is.
Hair, leaves and fences are pictures with holes (glTF's alpha mode MASK, `Surface::holes` in a game; the colour's own alpha counts too, and what it leaves nothing of is not taken along): both sides are seen, the shadow has the holes too, and what is thin stays as thick as it is at any
distance. A fence of which a quarter is bars hides 25, 26 and 24 of 100 points from 12, 25 and 50 m; with the usual fixed limit it was 35, 38 and nothing. (The
way: Wyman and McGuire, [Hashed alpha testing](https://cwyman.org/papers/i3d17_hashedAlpha.pdf), 2017.)

**A model or a scene by itself.** `engine_view_model` shows a `.glb`, `.gltf`, `.shape` or `.scene` without converting it and without the lab; drag to turn, wheel to come nearer, Left and
Right for the time of day, S for smoothing, N for the next movement. With `--picture` it needs no window, for scripts and tests:

```bash
build/engine/engine_view_model car.glb
build/engine/engine_view_model car.glb --picture car.png --size 1280x800 --from 30,15,6 --time 15:30   # --bare leaves out the ground, --whole the levels of detail; --help shows the rest
```

First it says what of the file is not shown, every extension that it does not know among it, and one that the file cannot do without is an error. A scene names its models by their place beside it; a missing one is named and
the rest is shown; data of a kind that only the game knows are named and passed over. Scenes with things made from prefabs are refused, for the viewer has not got the prefabs. It links `engine_scene`, `engine_card_core` and `engine_gltf` and nothing with cells
(`engine_view_model_no_cells`), and with `--one-number`, one number for all of a material as the lab draws it, its pictures are to the last byte those of a `ShownModel` in a `CardPainter` (`engine_view_model_test`).

**Less detail for what is far away.** `simpler_levels` (`render/simpler.hpp`) makes of any shape, or of all shapes of one thing together, levels of half the triangles each and says of each how many metres it is off at most, so
whoever draws takes the coarsest whose error is less than a pixel. Corners are only left out, never moved, so seams, hard edges and bones stay as they were and nothing cracks; pieces that hang on nothing go once they are
smaller than the error. The error is about the shape alone: for paint that mirrors, `SimplerRules::shine` = 1.5 keeps
light from running in streaks beside the gaps of doors, and a level is then a little farther off; `shine_of` takes it from the material, each shape of a thing its own.

`engine_convert` makes the levels (`render/levels_of_detail.hpp`) and keeps them in the `.shape` file as further lists of triangles for the same corners, so bones move them too and a level costs 12 bytes a triangle and nothing else. A `.shape` without them
is drawn as it was made. The card's renderer (`card/shapes_levels.cpp`) takes for each thing the simplest level that is off by less than `CardLook::detail` pixels (0.5; 0: none) at the nearest place of the box round it, towards the edges of a wide picture too, where a metre is more pixels than in the middle. What bends counts as near and as large as its bones make it. All parts of a thing go
together, so nothing opens between two of them; a simpler level is taken only once it is a fifth better than it need be and kept as long as it will do, so nothing goes to and fro. Maps of shadows and the surroundings ask for
themselves, whatever the eye sees: half a texel in a map of shadows, a whole one in the surroundings, in the corners of a lamp's six fields too, where a metre is up to three times as many. A frame in which all that is old asks the heap for nothing. `CardLook::show_levels` gives each level a colour. A mesh that `change()` has given other corners is drawn whole. Only a `CardRenderer` does this; a `CardPainter`, and so the lab, draws everything as it was made.

```bash
build/engine/engine_far_bench --drive 300                       # a street of cars made in code: memory, triangles, calls; with card_clock.cpp the card's time
build/engine/engine_far_bench --detail 0 --drive 300 car.shape  # of real ones, and without levels; --plain: and without packed pictures; --change FOLDER looks for jumps
```

A street of 55 real cars of eight models at 5 to 150 metres, 1920 x 1200: 57 ms on the card instead of 121, 12 million triangles instead of 59, and 576 MB instead of 1163 with the packed pictures and the smaller corners, which save memory but no time
that one can measure there. Most of the 57 is the light on surfaces with pictures.

Leaving out small groups of triangles one by one was tried and taken out again, for it wins nothing with these cars: in four of five 95 to 100 % of the triangles have two sides, so none is ever turned away, and of the fifth 8 % are. `build/engine/engine_detail_bench car.glb` measures the levels, `--shine 1.5` asks for that, and `--save FOLDER` writes the levels for `engine_view_model`.

**Cars of our own.** `scripts/build-cars.sh` draws them with Blender from measures (`scripts/cars/`: `panels.py`, `nets.py`, `wheels.py`, `cabin.py`, `signs.py` and `studio.py` serve any car, `tyres.py`, `pictures.py` and `pressing.py` draw treads, lamps from their traced lines and hollows pressed into metal, `round_skin.py`, `cab.py`, `handles.py`, `mirrors.py`, `tub.py` and `bumpers.py` serve any with rounded sides, a cab, door handles over a hollow, mirrors traced from ahead, a load tub, or a bumper with a hitch or with the round eyes that help to park, `s70_*.py` is what two of them share, `ute_8_*.py` are the parts of the rounder ute, `ute_6_*.py` those of the square-nosed one and `sedan_8_*.py` those of the sedan, and `ute_70.py`, `wagon_70.py`, `ute_8.py`, `ute_6.py` and `sedan_8.py` are one car each; `list.txt` names them all; every car wears the wheel its maker gives it, each a function in `wheels.py` measured from photographs; nothing in them is
from anybody's model, and they wear no maker's name; `SIGNS=FOLDER` before it adds the names and badges that a folder of your own describes, flat ones, ones that run round a wheel and ones that follow a badge which swells out, see `signs.py`) and makes them ready to drive; a colour can follow the folder, and `ONLY=sedan_8` before it builds that one alone:

```bash
scripts/build-cars.sh build/cars 0.30,0.02,0.02
scripts/lab.sh --cars build/cars
```

There they stand and drive between houses (`tools/lab/street_round.cpp`, `tools/lab/brick_house.cpp`), for their paint and glass to mirror. All but the first wear colours of the scene's
choice: it gives each its own `Surface` for the material "paint" (`ShownModel::dress`), so one model serves for all.

A car comes in three versions: fine near by, simpler from 10 m, simplest from 30 m. Near by its shadow is thrown by the middle one: the simplest one's panels stand
out of the fine paint by some millimetres and would darken it in spots (`engine_lab_car_model_test`). That costs 0.5 to 1 ms at 1920 x 1080 with a street full of cars.

What the physics has to know of a car (its box, wheels and mass) stands in a short text beside its shapes, `car.txt`; `tools/lab/car_facts.hpp` reads it. A model
from elsewhere that you may use is made ready by `scripts/prepare-cars.sh`.

**The people of the lab** are made by `scripts/build-people.sh` (`scripts/people/`: `folk.py` says who they are; `layers.py` lets no shirt poke through a
jacket; `movements.py` carries a recorded walk over to each body). They come from MakeHuman's bodies, clothes and hair, which are in the public domain, and
stand, walk and run as a real person was recorded: `tools/lab/people/CREDITS.md`. Each has 14 000 to 18 000 triangles and takes 1.4 to 2 MB.

## True pictures, slowly

```bash
cmake --build build --target engine_still
build/engine/engine_still --scene "Material balls" --steps 2 --paths 256 --picture out.png
build/engine/engine_still --model chair.glb --paths 256 --picture chair.png
```

`still/` gets the same scene as the card and follows light through it until the picture is right, in seconds or minutes: for stills as in a film, and as the measure of what the
card draws in milliseconds. Nothing in it is set by hand. Four times as many paths leave half the grain; the same seed gives the same bytes with any number of threads.
It names at the end what is not in the picture. `tests/still_surface_test` and `tests/still_light_test` hold it against sums on paper: white things in even light cannot be seen,
a closed room in the sun is dark, 1,000 candela make 250 lux at 2 m, a glowing ball makes pi L (r / d)^2.

Lamps reach without end there, as in nature, and all throw shadows; `--lamps end` ends them at `Lamp::reach` as the card does. `--light out.pfm` writes the light itself, for comparing.

## From a cell to a pixel

Where to begin if you want to change how the world looks. Six places, in this order:

1. `voxel/mesh.cpp`, `Mesher::build`: finds the faces that can be seen (`cube_faces`), joins equal neighbours to larger rectangles
   (`join_squares`, which asks a `key` whether two faces are equal), and writes four corners for each (`add`).
2. `voxel/mesh.hpp`, `Vertex`: what a corner knows. 8 bytes: its place, its material, its side.
3. `card/cell_meshes.cpp`, `to_rectangle`: packs the four corners into one rectangle of 16 bytes and sends it to the card.
4. `card/shaders/world.vert`: runs once for each corner. It unpacks the rectangle (`rectangles.glsl`), finds where the corner lies on the screen, and
   hands over (`out`) what the next step needs. Marked `flat`, a value is the same on the whole rectangle; without it, the card blends
   it from corner to corner.
5. `card/shaders/solid.frag`: runs once for each pixel, and says its colour. The sums are in `light.glsl`, which only puts
   together what `sky.glsl` (sky, haze) and its neighbours work out. `shadow.glsl` says how much of the sun arrives there, by
   looking into maps that `shadow.vert` has drawn before.
6. `card/shaders/finish.frag`: runs last, once for each pixel of the finished picture: from light, which has no upper end, to
   screen colours (`tone.glsl`).

The numbers for sun, sky and shade all come from one place, `view/daylight.cpp`. It works them out from the air of the earth and the
sun's place in the sky, so a change there changes everything together, and nothing can disagree.

Light in the shade comes from the sky with its clouds and from what stands before the sky. The lower one looks, the more houses and
trees there are, and they throw back warmer light. This one rule holds for floors and walls alike, so white stays white in the shade.

Corners are darker, because cells beside a face keep light from around away ("ambient occlusion"). `Mesh::shading` holds one bit for
each cell near the faces, and `corners.glsl` looks at the eight cells round the pixel's own, in front of the face. `voxel/corners.cpp`
does the same for the software painter. Only that light gets less (`lit` in `light.glsl`), never the sun's own: that one comes
from one side, and `shadow.glsl` says whether it arrives. Most engines put this shade into the corners of the rectangles. Here that would allow
only faces with equal shade to be joined, and a region of the city would have 10.1 instead of 6.6 million triangles.

How dark is not a matter of taste. At its foot a wall fills half of what a point of the floor sees, two walls that meet three quarters,
and at a distance of d blocks a wall one block high fills (1 - d / sqrt(1 + d²)) / 2. The shade follows that curve, but is stretched to end
after one block, because no cell further away is looked at. `mesh_test` counts rays to compare. But a wall
that hides the sky throws light back itself, and the paler it is the more, so `with_light_thrown_back` in `light.glsl` returns that part. Its
curve is from Jimenez, Wu, Pesce and Jarabo, "Practical Realtime Strategies for Accurate Indirect Occlusion" (2016).

**Water** has a program of its own, `water.glsl`. Four things come from it to the eye:

1. What it mirrors: what stands around it, as far as the picture shows that (`mirror.glsl`), else the sky with its clouds. Seen from above, water mirrors 2 % of the light, at a flat angle nearly all of it.
2. The sun, which glitters on the waves. Each wave is a small mirror, and the glint is as bright as the sun and the roughness say.
3. Its own colour. In a shadow only the sky lights it, and there is no glint.
4. What lies in it, the darker the longer the way through the water. For that the depths behind the water are drawn first, as a picture of
   their own (`Waters::draw_beds`), and only from land near water. Where no water is in view, nothing is drawn or asked for.

A game says what its waters are like, and the engine knows no river by itself:

```cpp
painter.use_waters(std::array{engine::Water{.red = 0.006F, .green = 0.04F, .blue = 0.045F, .sees = 6, .rough = 0.1F, .wind_east = 2}});
```

`sees` is how many metres one sees into it. Water can be cells (`Layer::water`, and `Material::water` says which one) or a plain surface
in `Picture::waters`, for a game without cells: `tools/lab/lake.cpp` shows that. The waves run with the steps of the game, so a halted world
has still water, and a game that is played again has the same waves.

`draw/software_painter.cpp` does steps 3 to 6 without a card. Water it shows in its plain colour. `card_test` compares the two, so a change of the light belongs in both.

## Try it

```bash
cmake --preset release && cmake --build --preset release --target engine_export engine_bench engine_look
build/engine/engine_export data/tiles build/regions 0,0 0,-1 -1,0 -1,-1        # x,z of regions of 512 m
build/engine/engine_bench build/regions/0_-1.vox
build/engine/engine_look build/regions/0_0.vox,build/regions/0_-1.vox 1200,700,256  -60,40,120,40,20,-60  build/look.png
```

## Tested on every pull request

`.github/workflows/engine.yml` builds the target `engine_tests` with warnings as errors, once in release and once in debug with sanitizers, and
runs the tests that need neither the map nor a graphics card. The same here:

```bash
cmake --preset debug -DCMAKE_COMPILE_WARNING_AS_ERROR=ON && cmake --build --preset debug --target engine_tests
ctest --preset debug -L engine_alone --parallel 8
```

Not tested there: the window and the card, the bridge to the replica, everything outside `engine/`, and races between threads (ThreadSanitizer).

What was compiled is kept for the next run (ccache). After a merge main is built once, without tests, so that new pull requests find it there.

`scripts/tidy.sh` lets clang-tidy look through what a branch changed (`--all`: through everything, about 20 minutes on a laptop). GitHub does it too, for all
that needs no graphics card. `.clang-tidy` says what it looks for, and why some of its checks are off.

**`ctest --preset release` leaves one test out: `engine_long_run`.** It takes half a minute (34 s) on a laptop
with nothing else to do, and over three minutes (188 s) on the same one when it is busy. Run it before a pull request that touches loading, memory or the graphics card:

```bash
ctest --preset long   # needs build/city-regions and a graphics card
```

It flies for more than ten minutes of game time over all 36 regions of the city, three rounds, and after the third the game may hold no more
memory and no more open files than after the first. `ctest --test-dir build` without a preset runs it with all others.

What the game *holds* from the system rises ever more slowly: about 210 MB at the start, 429 MB after 20 such rounds, 451 after 40, most of it
free, while what is in use stays near 135 MB. It is no leak. The system's allocator keeps several heaps, 13 here, so that threads do not wait
for each other. Each grows towards the most that was ever needed in it at once, and what is given back there waits for the next region.

A debug build lets Vulkan check every call to the graphics card (the validation layer), and a test fails on every message of it.
`scripts/get-engine-packages.sh --checks` fetches the checks into `build/packages`; without them a debug build says so and goes on. A
release build knows nothing of them. Everything on the card has a name (`card/named.hpp`), so a message says which thing is meant.

## Loading round the player

```cpp
engine::Errands errands(threads);                       // work beside the frames
engine::WorldLoader loader(world, painter, errands, {});  // world: a WorldSource, such as replica::RegionFolder
// in each frame:
loader.update(eye, velocity);     // takes what has arrived, asks for what is missing, lets go of the rest
loader.choose(camera, items);     // what to draw, nearest first
painter.draw(camera, items);
loader.state();                   // memory, gaps, what comes late, regions that could not be read
```

All calls to the `Painter` come from the thread that calls `update`. `LoadRules` holds the limits: how far one sees, bytes in
memory, bytes handed to the painter in a frame. The world is cut into columns, each inside a coarser one. A coarse column is
let go only when all four within it are ready, so a slow machine costs detail and never leaves a hole. If the memory does not
suffice, fine detail reaches less far. The memory limit counts cells and meshes that are kept, not what errands hold while
they work.

What is near comes first, and what lies behind the eye counts as twice as far: on a slow machine all that one looks at is there 14 to 29 in 100
sooner, and everything together no later. Land stays 48 m longer than it is asked for, at every edge, so walking to and fro loads nothing again
(`engine_loading_ahead_first`, `engine_loading_to_and_fro`). A changed block is seen in the next picture, a thousand at once too
(`engine_change_bench`; at the border of two regions `engine_land_changes_one_change`).

## Walking

```cpp
engine::LoadedLand land;                      // what the WorldLoader holds; not a copy
engine::Player player({x, y, z});             // where the feet are
// in each frame, after loader.update():
land.update(loader);
player.frame(land.cells(), land.solids(), seconds, {.forward = 1, .turn_right = 0.01F, .jump = false, .fly = false});
player.eye();                                 // place and direction for the camera
```

`Wishes` say what someone wants, not which key was pressed, so a keyboard, a gamepad, a test or a creature can give them. The
same wishes at the same steps give the same walk, whatever the number of frames or threads.

```bash
build/engine/engine_walk build/regions/0_0.vox,build/regions/0_-1.vox,build/regions/-1_0.vox,build/regions/-1_-1.vox engine/tools/walks/city.txt build
```

## Why was that frame slow?

```cpp
const Timed timed("mesh");  // from here to the end of the scope
```

Every thread writes start and end into a ring of its own, always. When a frame takes over 33 ms (not counting the wait for the player's limit, and more on a slow screen), `engine_play` names the part that
took longest by itself, and writes the last ten seconds of all threads to `build/traces`, as it does on F8 and when the program
fails. Open such a file in Chrome (`chrome://tracing`) or at `ui.perfetto.dev`. A name of a scope must
be a text in the program. `cmake -DENGINE_PROFILER=OFF` compiles all scopes away.

Of the graphics card it knows only how long a picture took from handing it in until the card was done, waiting for the picture
before included: the lines "card 1" to "card 3", and a number on F3. SDL_GPU 3.4.22 has no function for the time of a single
pass. The previews of SDL 3.6 have one (`SDL_GPUTimestampInfo`). From outside it can be measured: `tools/card_clock.cpp` lies between SDL and Vulkan
and has the card note the time at each pass (`scripts/render-check.sh`).

## Finding a way

```cpp
engine::WayRequests requests;                      // one for the world
engine::Journey journey(engine::Legs{}, where_to);  // one for each who goes somewhere
// in each step of the world
requests.step(jobs, map, solids);
const engine::Wishes wishes = journey.step(requests, ground, walker);  // the same wishes that a keyboard gives
```

- Each step from cell to cell is tried with the sweeps with which bodies move. So stairs, slabs, fences, doors and low ceilings need no rules of their own, and what is found can be walked:
  `ways_test` sends 796 walkers over random rubble, and all of them arrive.
- What someone can do and dislikes is in `Legs`: how high they jump, how far they fall, and how many metres they would rather walk round to avoid a jump, a fall or water.
- However many ask, a step of the world looks at no more than 1,024 places. A place costs 1 to 2 microseconds on one thread, and the searches share the threads.
- Whoever goes 64 m or further gets a way over cubes of 32 cells (`far_map`). A cube learns its steps once, only when somebody's way leads to it, and keeps what it costs to get from each
  place where one comes in to each where one gets out. Of a long way about 50 m are worked out cell by cell, and the next part is asked for 20 m before the end, so nobody stands still.
  A change in the land spoils only the cubes round it. `far_ways_test` compares 480 long ways with those through the cells: there is one exactly when there is one there, 1.9 % longer on average.
  In a square kilometre of Melbourne, 300 m and more apart (`engine_ways_bench`, one thread, half of 100 ways take less): 70.8 ms through the cells, 3.0 ms over the cubes, 0.74 ms when they are known.
- A way is checked again only when the land has changed, one part in a step, and only a few points ahead.
- Where there are no cells, `rigid/people/way_map` does the same over ground of any triangles and among bodies of any shape. It lays a net of points over the land where somebody searches, and
  keeps it for all of the same size: a new point costs 20 to 40 microseconds, a known one 0.2. `rigid_way_map_test` sends 119 walkers over hills full of boxes, and all of them arrive.
- `minds/keep_apart` corrects the steps of all who walk so that they do not run into each other. 1,000 in one throng take 1.8 ms on one thread. Walls it does not know: beside a drop there has to be a railing.
- To see it: `scripts/lab.sh --scene Crossing`.
- The search itself is `base/search.hpp` (A*). It takes any places and steps, and knows nothing of cells.

## What creatures notice and choose

```
search                       # goes where it was
  score 0.7
  when sure 0.4 to 0.6       # nothing at 0.4, all of its score at 0.6 and above
  when searched 5 to 4       # seconds; the other way round
  stays 1                    # second at least
```

- `minds/senses`: nobody notices at once. Who stands close is noticed in a fifth of a second, who is at the far end in two, and at the edge of the view or half hidden it takes longer. Who is out of sight is
  remembered with the place where they were seen, and after some seconds forgotten. A noise makes one half sure at most, and carries half as far through walls.
- To look for walls is dear, so each looks in one step of six, and not all in the same one. 1,000 creatures that look out for each other cost 0.32 ms a step on one thread, and no step more than another
  by a quarter (`engine_senses_test`).
- `minds/choices`: what one does next is what gets the most points ("utility scoring"). The points stand in a text, so a creature behaves differently without a compiler. A mistake in it is found when the game
  starts, with the number of the line.
- Both know no world: the game says whether the view is clear, and does what was chosen.
- To see it: `scripts/lab.sh --scene Guards`. Over each head stands what it does and how sure it is; lines show what it sees, where it goes and which place it has in mind.

## Things and creatures

A thing is only a number. What it is follows from the plain structs it has, and a loop asks for those it wants:

```cpp
engine::Things things;
const engine::Thing cart = things.make(engine::Pose{{x, y, z}}, Wheels{4});
things.each<const Wheels, engine::Pose>(jobs, [](const Wheels& wheels, engine::Pose& pose) { ... });  // on all threads
things.each<const Wheels>([](engine::Later& later, engine::Thing thing, const Wheels& wheels) { if (wheels.count == 0) later.remove(thing); });
```

- **Changes wait.** Inside a loop nothing may be made or removed; `Later` writes it down, and it is done when the loop is over, in the
  order in which one thread would have met it.
- **A handle never lies.** The place of a thing that is gone is used again, but an old `Thing` does not name the new one. What a `Later` wanted of a thing that is
  gone by then does not happen, and `Things::came_too_late()` counts it. A store that is full throws `std::length_error`; `Things(most)` says when.
- **Pictures lie between two steps**, so everything has a `Before`. Whoever puts a thing elsewhere sets that too, or it is seen
  flying there. `Creatures::put` and `Player::put` do.

What a game does to its things in each step can be a list of systems. Each names what it reads (`const`) and what it writes:

```cpp
engine::Systems systems;
systems.add<const Wind, Motion>("wind", [](engine::Things& things, engine::Jobs& jobs, float seconds) { ... });
systems.add<const Motion, engine::Pose>("move", ...);  // waits for "wind", which writes what this one reads
systems.add<Hunger>("hunger", ...);                    // beside both of them
systems.run(things, jobs, seconds);
```

- **The result is that of one after another**, in the order in which they were added, on any number of threads. `systems.order()` says
  who waits for whom.
- **Whoever touches what they have not named is stopped** with an error that gives the system's name, every time, not only on the day
  on which it would have gone wrong. The check is made once for a loop, not for each thing.
- **Making and removing** goes through `Later`, and is done after the last system. A system that needs it at once is added with
  `add_alone()`: nothing else runs meanwhile.

What happens is told and heard. Nobody has to know who listens:

```cpp
struct Landed { engine::Thing who; float hard; };
later.tell(Landed{thing, 3});                                      // in a loop or a system
things.next_step();                                                // once in each step
for (const Landed& landed : things.told<Landed>()) { ... }         // any number of listeners
```

- **An event lives for exactly one step:** the one after that in which it was told. So nobody misses it because they run too early, and nobody hears
  it twice. The order is that of one thread, on any number of threads. Telling one takes about 7 ns.

A game says once which fields its structs have (`description.hpp`; C++23 cannot ask a struct), and gets three things for it:

```cpp
kinds.add<Glow>("glow", engine::field("colour", &Glow::colour).as_colour(), engine::field("reach", &Glow::reach).within(0, 50));
```

- **Prefabs**: a text says what a lamp is, that a tall lamp is a lamp but higher, and of which parts a carousel consists (`prefab.hpp` shows how it is
  written). Each lamp can be made a little different. When the text changes, `renew()` gives all of them the new values, but for what somebody has
  changed on one of them: that is found by comparing it with what the old text said. A mistake in the text is reported with its line.
- **A window onto any thing**, with a knob for each field, that nobody had to write: `view/thing_knobs`.
- **Whoever forgets a field is told**, for then there is a gap between the others.

Try it: `scripts/lab.sh --scene "Square from a text"`, then Tab.

**Scenes** (`scene/scene.hpp`) are things in a file. Each gets an id that it keeps for ever, a name in any language, and the path of a model:

```
scene 1 last=12
thing 7 name="Großvaters Käfer" model="cars/beetle.shape"
  pose at=3,0,8
thing 9 model="cars/beetle.shape" part="left door"
  pose
  hangs on=@7 at=0.8,0.5,0
thing 12 prefab=post
  glow reach=20
end
```

```cpp
engine::Scene scene(kinds, &prefabs);
scene.load("square.scene");                        // or an error with file, line and reason, and the scene is as it was
scene.fill(snapshot, clock.part(), models);        // `models` says which meshes a path means: SceneModels
scene.save("square.scene");                        // survives a power cut; the same things give the same bytes
```

- **Only what is different is saved:** from a fresh one of its kind, or from the prefab. Things name each other by `@` and an id.
- **Sizes** (`Sized`) go on to whoever hangs on a thing. One that is not the same each way is only for what carries nothing, or its children would be skewed.
- 10,000 things in families five deep: 20 ms to save to the disk, 16 ms to load, 0.7 ms for `fill()` in each picture (`engine_scene_test`, `engine_scene_fill_test`).
- Lamps and bodies are not in the files yet: their units are about to change.

`Creatures` are the first to live there. All of them move at once, so none can know where the others will be. But two boxes that do not
touch have a gap between them, and if each goes no further than to the middle of the widest one, they cannot meet. So before every step
each body gets a room of its own (`Crowd::elbow`), and no way out of it at any speed; the threads need no order and no second round. The
player is one of them (`LandWithCreatures`), and builds nothing where somebody stands. Those that were put into one another are pushed apart.

`engine_play --creatures 1000` shows them, as plain figures of one colour (`view/figures`). Without it one walks about near the player, and none in a test.
They are not saved with the world: whoever leaves it and comes back meets others.

## Movements

```cpp
engine::Acting acting(role);                          // one for each character; `role` says what all of its kind can do
acting.set(kSpeed, metres_a_second), acting.tell(kJump);
acting.step(1 / 60.0F, heard);                        // `heard`: feet that touched the ground in this step
engine::stand(skeleton, acting.stance(), stood);      // where each bone is
```

- **A clip is packed when it is made.** Only those moments stay from which the others can be reckoned, and a turn takes 6 bytes instead of 16. How far a
  bone may lie off is given, and how far one does is measured at every moment: 1 mm if nobody says otherwise. A walk becomes about a seventh as large.
- **Walk and run are one state**: by the speed both are mixed, and go round in the same time, so that the left foot meets the left foot.
- **Nobody jumps.** One state fades into the next. Whoever changes his mind in the middle goes on from exactly how he stands. The test does that sixty
  times a second and looks whether steps an eighth as long also move every bone an eighth as far.
- **A second layer** does something with a part of the bones only: someone waves while they walk, and the legs know nothing of it.
- **Marks** in a clip are heard exactly once, however long the steps are: a foot, a fist, the end of a jump.
- **Who is far away is reckoned less often**, down to every eighth step, and moved evenly between. Measured with 65 bones, half walking and half running:
  5.6 us in a step near by, 1.3 us far away, and nothing from the heap.
- **Paced: no foot slides.** If the input is a speed, a round takes as long as the mixed stride needs at that speed. Before, someone a little slower than
  the walk was made for took steps that were too short and too slow at once, and slid at 0.22 m/s; now below 0.1, which the scene "People with bones" checks. `pace_of()` measures
  how fast a movement goes, so nobody has to type that in. Movements that are mixed must have the same foot on the ground at the same time: a run that began
  half a round later than the walk slid at 0.44 m/s.
- **Feet find the ground.** `Feet` puts each sole as much higher or lower as the ground under it is, turns it with a slope, and lets the hips down as far as
  the lowest foot asks. The game says where the ground is, with a ray or however it knows.
- **The skin is bent on the graphics card**, before anything is drawn (`card/skins`, `shaders/skin.comp`): a small program puts every corner where its up to
  four bones have it, once for each picture, and shadows, depths and the smoothing over time then take the result like any other shape. A test draws rods
  that were bent there beside the same rods bent by the processor: of 39 000 pixels none differs by more than 1 of 255. Twenty people of 9 944 triangles
  each cost 0.08 ms on a Radeon 780M, less than one of the three shadow maps that they are drawn into.
  What cannot bend, because it has no skin, a bone is missing, or the 67 million corners that fit one picture are used up, stands as it was modelled; the log says so
  and `CardNumbers::things_stiff` counts it. A shape with a skin and more than 4,194,240 corners is refused.

A character in a game: `ShapeModel` from a file has the skeleton and the clips, a `Role` says what follows what, and then for each step
`acting.step()`, `stand()`, `feet.stand_on()`, `skin()`, and for each picture `ShownModel::show(places, groups, who, bones)`. `tools/lab/people.cpp` is all of it.

## Damaged files

No file from outside may stop the engine or fill the memory. A region that is empty, cut short, changed, too large in its own
words, unreadable or no file at all stays empty and is named once in `LoadState::problems`; the others load as usual, and every
minute or so it is looked for again. What is in memory already stays when its file goes. A wrong line in
`config/block_colours.txt` costs only itself. Without that file all blocks are grey, and the engine says so at once. `tests/broken_files_test.cpp` does all of this on purpose, with a fixed seed.

When a painter says that it has no room (`NoRoom`), the world gets by with less detail and tries a little more every ten seconds.
`CardPainter` says so when it gets no further buffer for meshes. A card that is missing, lost, or without room even for the picture
itself ends the program with a sentence. `tests/card_faults_test.cpp` refuses, one after another, everything the engine asks of SDL, and
`tests/run_faults_test.cpp` does it to a whole game: it ends with code 1, one line in its log says why, and its destructor still saves.

The checksums are against damage, not against forgery: whoever writes a region with a right checksum can put any blocks in it.

## Hands

`step_hands` runs once in every fixed step, after the walker's own. It follows the player's line of sight for 5 m and turns the
wishes `strike`, `use`, `pick`, `slot` and `scroll` into a deed: the list of cells that change, all together or not at all. Whoever
owns the land carries it out (`engine/change`), with what follows from it, such as the other half of a door.

- Striking takes a quarter of a second for a cell, whatever its kind. Looking away begins it anew.
- Held down, `use` places four a second. Nothing is placed into a body that it would stop, the player's or anyone else's.
- A click on a door, trapdoor or gate opens or shuts it, once for each press. Whoever crouches builds there instead. A body in
  the way of a shutting door is moved out gently by `step_body`, as out of any wall.
- Two halves of a kind fill a cell: click on the open side of the first. A door hangs on the side where one aims, or where a wall
  is; two beside each other open away from one another, and the first is turned round for that if need be.
- The engine knows no doors: `HandTable` says for each number what a click makes of it, how it is kept in the row, and which form
  it takes for each side and direction. For the replica, `adapter/replica_play` works that out from the names, and joins fences,
  walls, panes and stair corners by the same rules as the generator. A test compares the two.

```cpp
player.frame(land, seconds, wishes, [&](const engine::Walker& walker, const engine::Wishes& now) {  // after each step
    {
        engine::Ground ground(land.cells(), land.solids());
        step_hands(ground, land.hands(), hands, walker, others, now, {}, 1.0F / 60, deed);
    }
    if (!deed.empty()) {
        changes.change(deed);  // a LandChanges
    }
    changes.end_step();
});
```

`engine_walk` has orders for all of it. This list builds a stair and climbs it, opens a door, goes in and shuts it:

```bash
build/engine/engine_walk build/regions/0_-1.vox engine/tools/walks/build.txt build
```

## Changing the world, and saving it

```cpp
Errands errands;                                         // in this order: each may use those above it
WorldSave save(SavedWorlds(folder).folder_of("My town"), kRegionEdge);
WorldLoader loader(world, painter, errands, rules, &save);
LoadedLand land;
LandChanges changes(loader, land, jobs);
// in every fixed step
const DeedNumber number = changes.change(deed);          // 0: refused, and nothing has changed
changes.end_step();
// in every frame
save.update(seconds, errands);                           // saves every three seconds, beside the frames
for (const std::string& problem : save.take_problems()) { tell(problem); }
// before leaving
const std::string wrong = save.save();
```

- **A deed is done as a whole or not at all.** Each change says what it expects to find (`before`), so of two who take the same stone
  one gets it. Whoever asks for a cell sees the new one at once, in the same step.
- **What follows is the game's business.** `CellRules::follow` is asked about every change and may add others: the other half of a
  door, a torch whose wall is gone. If one of them is impossible, the whole deed is refused. `undo` is a deed like any other.
- **The same list gives the same world** on any number of threads. `fingerprint()` is one number for all changes so far.
- **The picture follows all in one piece.** Only sections whose faces can change are meshed again, ahead of all other loading.
  The coarser levels follow when nothing has changed for three quarters of a second.
- **Region files are never written to.** A save holds the changed cells and what the land had there. If the region files are made
  anew from a better map, a change is put in where the land still has the same; `misfits()` lists the others, and they stay in
  the save. A door may then keep only one half: each cell is judged by itself.
- **A power cut costs the last few seconds, never more.** Every file is written beside the old one, brought to the disk and then takes
  its name; the one before stays as `.older`. A damaged file is noticed, set aside as `.damaged`, and the older one is used; so is
  one that the disk cannot read any more. A file of a newer program is not touched. A second program that opens the same save is refused.
- **A save holds one moment, all of it or nothing.** Two things could break that, and a forced end showed both: 238 of 300 left a mixture.
  *Between the files:* a deed across a border lies in two of them, the player's hands in a third, and each takes its name by itself. So
  all are first written beside their places, then a small list of them goes to the disk (`together`), and only then do they take their
  names. With the list the matter is decided: whoever opens the save next finishes what is on it, and without it nothing has happened.
  It is finished only if all of it can be: if one of the files is lost, or another program (also one that knows no lists) has opened the
  world since, which the number in the file `world` tells, nothing is put anywhere, the files are kept as `.damaged` and the player is told.
  The price: one file that cannot be written holds back the whole save. The player is told that too, and it is tried again.
  *While copying:* the game goes on while an errand saves, so an errand that reads one region after another gets half of a deed.
  So `update()` takes everything between two steps, by pointers; what is changed meanwhile is a copy.
- Names that the game may need while playing belong into `WorldSource::may_become()`. Others work as well, but are seen a little later.

## The log, and our own mistakes

`log_note("world", "region {}, {}", x, z)` writes a line with the time, the thread and a category; there are also `log_detail`
(at first only in debug builds), `log_warning` and `log_error`, which are shown in the terminal as well. Whoever says a line never
waits, and asks nothing of the heap if the text has less than 512 bytes; it takes about 1 µs. A thread of its own writes, to the disk and to the terminal, and
finds the names for a call stack. (In a release build functions can be missing from
it: those into which the compiler has folded another, which `addr2line -i` knows, and those whose last call became a jump.) There is room for 2,048 lines. If more is said than can be written, lines are lost: the log then has
`(2208 lines were lost here: …)` where they are missing. The last 256 places are for errors only, so those are lost last.
Without a `LogFile`, as in a game that gives `run()` no `logs` or `engine_play --test` without `--logs FOLDER`, there is no such thread: then warnings and errors are written at once by whoever says them.
The game keeps its last 5 files in `~/.local/share/victoria/logs`.

`ENGINE_MUST(x)` is for what cannot be false unless the program is wrong: it logs the expression, the place and the call stack, and ends
the program. Only at such an end, and when the `LogFile` is closed, someone waits until the log is written, 10 seconds at most. `ENGINE_SHOULD(x)` logs the same, but goes on; it is false then, so the caller can leave. Mistakes of players,
files and disks are no matter for either: those throw exceptions.

When the program ends by one of these, by an exception that nobody caught or by a signal (SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT), the
log is written out first, with the thread and, for a signal, the instruction's place in the file, for `addr2line`. The
signal then goes on to whoever was there before, so the system can still keep a picture of the memory. In the same way a handler for `std::terminate` that was set before the `LogFile`
has its turn after the log, for
`ENGINE_MUST` as well. The log waits 10 seconds at most for its own disk before that, all in all. So `run()` opens the log after
`profiler::write_when_crashing`: first the last words, then `crash.json`, which may take a minute on a busy computer. Only SIGKILL and a power cut leave no time.

## Measuring

`engine/measure` counts what each thread asks of the general heap. Only a program that links `engine_measure` is counted: its `new`
and `delete` take the place of the usual ones, and all other programs have nothing of this in them. With AddressSanitizer or
ThreadSanitizer it listens to the sanitizer's heap instead, so that their checks all stay. A test that links `engine_measure_refusing`
can also refuse a request, to see whether the program goes on (`measure/heap_refuse.hpp`).

```cpp
heap::Record record;                               // notes who asks, on this thread; leave it out to count only
heap::Meter meter;
...                                                // a frame
const heap::Count frame = meter.next_frame();      // how often, and how many bytes
for (const heap::Place& place : record.places()) { tell(place.asked, place.functions); }
```

`engine_steady_frame_test all` says how often a frame asks, and where. When nothing new happens it is never: standing still, walking
against a wall, with or without the keys on the screen. Walking slowly for a minute, while land comes and goes, it is 0.04 a frame
on average and 10 at most. The numbers are the same in a release build and with AddressSanitizer. A test holds them there.

The game itself is counted if it was built with `-DENGINE_COUNT_HEAP=ON`, as in the preset `debug`: F3 shows the last frame's
number, and a `--test` ends with a list of the places. The test `engine_play_requests` holds it at what is true today.

Races between threads, which AddressSanitizer does not see, are looked for in a build of its own, `build/threads`:

```bash
cmake --preset threads && cmake --build --preset threads && ctest --preset threads
```

That runs the tests of `base/jobs`, `base/errands`, things, systems, creatures and saving, and those parts of loading and of changing
the land that have real threads, in a few minutes. One more test
makes a race on purpose, and fails if nobody notices it.

## Playing a game again

`engine_play --record walk.game` writes down every step of the player, a second at a time, so that after a crash all but the last
second is there. `engine_play --replay walk.game` plays it again without a window, as fast as it goes, and compares the state after
every second: the player, what their hands do, the creatures, and all that was changed in the land. So a fault that someone met once
can be met again, and a change that should change nothing can prove it. It holds for one build on one kind of processor, and for the
same regions: their checksums are in the file.

What is written down is what each step got: the player's wishes, once the window has turned keys into actions and the menu has taken
its share, and where they looked. No key is in the file, so it plays the same after someone has bound others.

It works because everything that moves hangs only on the fixed steps, never on the frames, the threads or the disk. Three rules:

- Whatever a step depends on belongs into `hash_of()` (`hands/played_game.hpp`); the creatures give it `Creatures::fingerprint()`.
  Whoever adds something that moves adds it there, or a difference is not noticed.
- A recorded step waits until all land that it could need is loaded (`view/known_land.hpp`): 16 metres round the player, and with
  creatures as much more as they may be away. The game's `ready()` says so before every step. In a game that is not recorded, land that is still to come is a wall.
- A recorded game has a save, in a folder that is thrown away afterwards. Without one, land forgets what was changed when it is let go,
  and when that happens depends on the threads. `check_repeatable()` refuses such a game.

If a recorded game crashes, the last second is missing in the recording, and the save stays behind: a folder `engine_play_world_N` in
the computer's folder for temporary files. It may be deleted.

**In a game of your own.** The class says that it is `Recordable` too (`app/game.hpp`), and `AppRules` get a file to `record` or to `replay`:

| Function | What for |
|---|---|
| `write_start`, `begin_as` | how the world begins, and beginning so |
| `fingerprint` | one number for all that the next step depends on |
| `write_step`, `read_step` | only if `frame()` leaves something for the steps, such as where the player looks |

The engine writes down what each step gets, and plays it again through the same loop with a painter that draws nothing. A game that begins
anew by itself, with another level for instance, says `host.began_anew()`, and the next recording begins: `walk_2.game`. The file knows the
game's title and the names of its actions; with others it is refused, for a step knows an action only by its place in the table. When a
step throws, the steps up to that one are in the file, so the replay ends in the same error.

The states are the same in a release build and a debug build on the same computer. For another computer or another compiler nothing is
promised. `engine_lab --record fall.game` and `--replay fall.game` show it. The city still writes its own, older kind of file.

## Decisions and why

- **Bodies stand on whole numbers**, 65536 to a metre. So a body touches a wall exactly, is never a hair inside it, and 300 km
  from the middle all is as exact as in the middle.
- **One axis at a time, through every cell on the way.** Nothing is too fast to be stopped.
- **The world moves in steps of 1/60 second**, pictures are drawn between them, and the view turns with every frame.
- **The world moves by a tenth of a second at most in one frame**, however long that was: nobody is thrown through the land.
- **A slow frame is no halt.** Only when the window was hidden, the computer slept or a world was opened, or for a single frame of
  over a second, is the time left out of the numbers and of the automatic sharpness, and `--test` says how much that was. All
  other long frames count: a row of them is a slow computer, which needs fewer pixels most of all.
- **The game knows actions, never keys.** `platform/bindings` says which key does what; only `card/` and, for tools, `panel/` know SDL, and
  `tests/layers.cmake` keeps it so. If a key already does something else, the two swap, so nothing is lost by accident.
- **Each game names its own actions**, in one table (`platform/action_table`; the city's is `tools/play/keys.hpp`). Every row says which
  action it belongs to, and a missing row, name, label or key does not compile. The engine has only what all games need: going, the menu,
  full screen, numbers, sharpness, a trace, next and previous. A key that a game wants for itself is taken from those.
- **The game fills a `Picture`, the engine draws it.** So models, lamps and a sun can be added without changing a game, and a game never
  sees the graphics card. The lists keep their memory: a frame like the one before asks the heap for nothing.
- **The game is a class, because of its destructor.** It is the one place that C++ passes through after an error too, while card, window and
  threads are still there. What is saved there must not throw again (`base/quietly`).
- **The wait for a frame limit comes before the keys are read**, so a limit makes no answer late.
- **Land that is not loaded is solid.** Someone put there waits until it comes, and nobody falls out of the world.

- **One format in memory and in the file.** A section keeps a list of the few kinds it holds, and for each cell only a place in
  that list, or runs of equal cells where that is smaller. Loading is reading and checking. Air and rock take no bytes.
- **Names, not fixed numbers.** A region file lists the names of its kinds. New blocks never break an old file, and the
  engine never needs to know what a name means. Extra data of a cell (the words on a sign) are bytes for the game to read.
- **Damage is noticed.** The head and every section have a checksum, so one bad section costs only itself.
- **32 cells, not Minecraft's 16.** Fewer pieces to draw and to look after, and a row of 32 cells fits one machine word: the
  mesher handles 32 faces in a few bit operations.
- **Vertices of 8 bytes**, places in sixteenths of a cell (as fine as Minecraft's shapes), four to a rectangle. One list of
  indices serves all meshes.
- **Shapes are measured once.** Every shape is cut into 16 x 16 x 16 when the table is built; its true surface comes out,
  without faces inside a stair, and joins with the next stair's.
- **Unknown is not empty.** Where nothing is loaded, no wall is drawn.
- **The card reads rectangles, not corners.** 16 bytes for each, straight from a few buffers of 64 MB. One list of commands
  draws all sections in a buffer, and sides that face away from the eye are not even listed.
- **Light first, screen colours last.** The card adds up light without an upper end and only then makes a picture of it, so glass
  tints as it should, and the light of lamps is simply added.
- **Things that stand close together shade each other softly.** `CardPainter::draw_occlusion` looks along a few lines through each pixel how
  high its neighbours stand before the sky (`shaders/occlusion.frag`, GTAO). Only light from around gets less, never that of the sun, a lamp, a thing that
  glows or the air before it: each surface notes how much of its light came from around, and by how much more of the red than of the blue. So beside
  sunlight the shade takes the blue of the sky (`shaders/around.glsl`). Beside a ball on a floor it comes within 0.04 of the exact share (`engine_card_occlusion_test`). It takes
  0.95 ms at 1920 x 1080 where near things fill the picture, for it is worked out for each second pixel and far looks take smaller depth
  pictures; the budget is 1.5. It needs edges that are smoothed over time (`AppRules::smooth_over_time`), as the lab has them. What a game asks for and does not get, because one thing needs another or the card refuses, its log says once (`app/effects.hpp`).
  Water and glass are drawn after it, into the light that it has left, so what they mirror stays as bright as without it; without water or glass in
  view that second pass is left out.
- **What is neither smooth nor dull mirrors a blurred sky.** `soften()` in `view/daylight.cpp` works out the sky with land under it as surfaces
  of six roughnesses show it, each direction as the mean of 96 looks, spread as GGX says. The sky is the same on both sides of the sun, so 16 x 24
  directions are enough, and all lies in the sky's own small picture on the card. It takes 5 ms for each new place of the sun.
  `engine_daylight_test` compares it with the exact sums: 1 to 3 % off on average, 15 % at most, close to a high sun. The simple
  mixture before it was off by up to 34 % at noon, and with a low sun some things were nearly four times too bright.
- **No light is lost between tiny mirrors, and none is won.** A surface is made of them, and what they hide from each other they throw on. How much that is, and
  how much they mirror at each angle, `mirror_table()` in `view/surface.cpp` adds up exactly when the program starts; the card reads the same numbers from a row below the sky's own picture. What light
  a surface sends from a lamp to the eye is the same if the two change places (Kulla and Conty, "Revisiting physically based shading at Imageworks", 2017).
  `engine_surface_test` puts white, black and metal things of ten roughnesses in light that is the same from everywhere: what comes back is right to 0.002.
- **Glass and water have one order, whatever they are made of.** `render/panes` sorts the panes of cells, models and shapes and all water from far to near. Of boxes along the
  axes the eye can tell which may hide the other; what turns goes between them by its middle,
  and what lies in another thing after that one's far side and before its near one: a bottle in a tram before the windscreen, seen from the driver's seat. `engine_card_panes_test` draws four kinds behind each other in all 24 orders
  and works out the colour by hand: 1 of 255 steps off at most. 10,000 panes of cells, a lake and 200 things are in order after 1.9 ms, and with 2,000 things after 12 ms, on a computer that did much else (`engine_pane_order_test`). What is closed all round is one body of
  glass with two surfaces, also if its material asks for both sides; only an open sheet, and a body whose glass the eye is in, show their backs: a dome with an outer and an inner wall has air round the eye, and counts once from there too. Of a simpler level it is that level's own triangles that are asked. What only fades, such as paper, is no glass and always shows them. Metal lets nothing through: clear metal hides what is behind it as far as it is metal.
- **Lamps are mirrored as brightly as they are.** A single look that meets a small bright thing would leave a speck, so what it brings has an upper end: by day as bright as what is white in the sun, and when the sun has gone
  down four times what the eye still tells from white. Varnish mirrors each lamp that reaches it, and the picture of the surroundings is lit by the 16 lamps nearest to it, varnish there too. `mirror_lamps(false)`, or a tick
  under "Light" in the lab, takes the lamps out of varnish and surroundings; things that glow and stand in the picture are mirrored all the same. `engine_card_night_test` has the numbers.
- **Smooth things mirror the clouds too, not water alone.** With the map of the clouds a small copy of it is made, in ever smaller sizes; the
  rougher a surface, the smaller the size it reads (`mirrored_from` in `shaders/surface.glsl`). Dull ones leave the clouds out: they are lit from
  half the sky at once, and that light knows no clouds. `engine_card_mirrored_clouds_test` holds a picture of a polished floor, upside down,
  against one of the sky above it: at most 5 of 255 steps apart in any tile, as many as without clouds. Try `engine_lab`, "Material balls".
- **Smooth things and water mirror what stands around them.** `CardPainter::draw_mirrors` follows each look through the depths of the picture
  before (`shaders/mirror.glsl`) and takes the light it finds there; where that picture does not show it, the sky is mirrored as before. Rough
  things send each look a little astray, four pixels share theirs, and the smoothing over time does the rest. `engine_card_mirrors_test` works
  out by geometry which pixels of a mirror floor must show a glowing ball: at most 6 of 100 of them do not, and at most 3 of 1,000 others do;
  and that the edges of a line on the ground stay straight in an upright mirror, right to the pixel.
- **Smooth things also mirror what is behind the eye.** `Painter::mirror_around` takes a box, a room or a street, and a place in it. From there the card
  takes a picture all around, on the six sides of a cube, of the shapes that say they surround others (`ShapeGroup::surrounds`): `card/surroundings.cpp`.
  All six at first, then one side for each picture, so a change shows after six. What the picture before shows comes first, then this, then the sky. As
  it was taken elsewhere, each look is followed to the wall of the box and that place is looked up (Lagarde and Zanuttini, "Local image-based lighting with
  parallax-corrected cubemaps", 2012). `engine_card_surroundings_test` hangs a lamp on the wall behind the eye and compares its image with geometry: at most
  1 pixel off in twelve cases. A street of 20 houses costs 0.33 ms for each picture (Radeon 780M).
- **Cells, boxes and shapes stand in the same light.** All that is solid, cut out or clear reads the light that surfaces throw on each other
  (`Painter::throw_light`) and the picture of the surroundings, whatever it is made of: `shaders/light.glsl` says for all of them where these lie.
  `engine_card_parity_test` draws one cube in all three ways under each light: at most 2 of 255 steps apart. A game that gives neither pays for two
  questions in each pixel. But only shapes throw such light and are in the picture of the surroundings: a game with walls of cells adds shapes for them.
  It takes about 1.2 ms where water fills all of 1920 x 1080 points, and 0.3 ms for a few shiny balls. A second drawing of the whole
  world, seen from under the water, would be exact, but would cost as much again as the world does, for each height of water.
- **A room without a window is dark.** `CellLight` (voxel/cell_light.hpp) lets the light of the sky, and of cells whose `Look::light` is not 0,
  spread from cell to cell through what is open, up to 15 cells far. When a door shuts or a lamp goes out, all light that may have come from
  there is taken away first, then what is left flows back in: `engine_cell_light_test` compares that with sums that try every cell again and
  again. A change costs 0.04 ms, a box of 256 x 128 x 256 cells 0.3 s from nothing. `Painter::light_cells` takes the levels; on the card they
  are a stack of pictures, so blocks, models and shapes all find their light by where they are, for two or four looks each. The lab's "Dark
  house" shows it.
- **The same for the land that comes and goes.** `LandLight` (view/land_light.hpp) keeps a box of 8 x 8 sections, as high as the land, round the
  eye. Errands work it out, 1.0 to 1.7 s from nothing in the city, later a few columns at a time and changes first, and the painter gets 8 sections a picture, so no picture waits for it.
  `engine_land_light_test` walks on while all that is under way and compares what is near with the light of all the land worked out at once.
- **The eye gets used to the light.** `Painter::adapt_eye` (`view/eye.hpp`): a small copy of each picture says how bright it is, by the
  logarithm, and one pixel on the card remembers how far the eye is open and moves there: about a second into the dark, less before what is
  bright. Not all the way, so that night still looks like night. It costs 0.07 ms at 1920 x 1080, and the processor never waits for the number.
  Whoever wants none keeps the exposure of the day. Try it: `scripts/lab.sh --scene "Eye and lamp"`.
- **Five fixed views.** `scripts/five-views.sh` draws the city from five places, always the same, with all that the light can do, and says how long
  a picture takes while walking there. Step E of the roadmap is judged by them. Lamps in the land are weak beside the sun, as real ones are; the
  eye gets used to a room, so it is not dark. A lamp under a ceiling lights that ceiling as its level says: before, such a ceiling had dark bands.
- **Each part of the view knows its lamps.** It is cut into 16 x 9 x 24 boxes, and a pixel asks only the lamps that reach into its box
  (`view/lamps`). A thousand lamps of 3 m, about ten of them at every point of the floor, make the solid things and their light take 4.65 ms
  instead of 2.1 at 1920 x 1080 with 4 samples on a Radeon 780M, and 4.15 ms with edges smoothed over time; the budget is 5. The lists take
  the processor 0.16 ms. Try it: `scripts/lab.sh --scene "Many lamps"`; time it with `tools/card_clock.cpp`, which works with every game.
- **Fine patterns on blocks**: `Material::pattern` says which one, `Painter::use_patterns()` what they look like. They make a colour lighter
  and darker, half the light on average, so that from far away a material looks as it did. `make_grain()` works out that of asphalt, gravel or
  concrete: nothing is taken from a photograph or another game. It repeats every four metres; the same picture seven times larger and softly laid
  over it hides that. Blocks with a pattern are not made lighter or darker one by one: a road is one surface. On what is solid only, not on
  leaves, glass or water, and only as colour: the grain does not catch the light. The software painter shows the plain colour.
  `engine_grain_test`, `engine_card_pattern_test` (it lies still in the world, also 300 km out). Cost at 1920 by 1080 where a road fills half
  of the picture: 4.5 ms before, 5.0 with it.
- **A lamp can throw shadows.** `Lamp::shadows` gives it a sheet with six fields: what it sees to the east, west, up, down, south and north
  (`card/lamp_shadows.cpp`). It is drawn anew only if something in the lamp's reach has changed, which costs 0.08 ms in the lab's small yard. What
  asking the sheet costs each pixel is lost in the noise there: 1.8 to 1.9 ms for the world without shadows, 1.8 to 2.0 with, at three times the
  lab's size. A thousand lamps without shadows became 5 % dearer by it (6.4 to 6.8 ms, "Many lamps", the same
  size). `engine_card_lamp_shadows_test` calculates for each pixel whether a ball stands before the lamp, in 11 directions: none is wrong but
  for the soft edge. Eight sheets take 38 MB, once a lamp has asked. Try it: `scripts/lab.sh --scene "Eye and lamp"`.
- **Four shadow maps round the eye, each four times as wide as the one before.** Near ones are fine, far ones reach 1.5 km. They lie
  round the eye and not only before it, so turning the head needs no new map, and what stands behind you still throws its shadow.
- **Pictures on shapes** (`view/texture.hpp`, `card/textures.hpp`) lie in arrays: all of one size, each in a layer of its own, so that they never
  mix at their edges as they would side by side in one large picture. The smaller versions for far away are mixed as light, not as screen
  colours, or everything would get darker with distance. The card may take up to 16 points along a slanted surface, which keeps a floor sharp
  into the distance. The scene "Pictures on surfaces" in the lab shows it. Memory: a third more than the pictures themselves.
- **A relief makes flat things look laid and carved** (`view/relief.hpp`). A second picture beside the colours says how each point leans and how rough it is.
  `shape_colour.glsl` leans the normal by it, before `light_from()` works out the light, which does not know of it. Only the light changes: the outline
  stays straight, and joints throw no shadows. Smaller pictures keep the slopes that they lose as roughness (Toksvig, 2005), or walls would glitter
  from afar. `engine_card_relief_test`: a flat floor whose relief leans is at most 1 of 255 beside a floor that leans itself. The scene "House without
  cells" is made of beams with reliefs. Shapes, models from files and the faces of cells have them.
- **Pictures can be packed as the card reads them** (`view/packed_picture.hpp`): a quarter of the memory. Colours as BC7, two numbers (normals, slopes) as BC5,
  one as BC4, each with the smaller sizes, by an encoder of our own. 2048 x 2048 points and all smaller ones take 7 s of one thread as BC7 on a Ryzen 7 PRO 250, with all 16 threads 0.7 to
  1.1 s while other programs were building, and 0.05 s as BC5. The same bytes on every computer and with any number of threads. `engine_card_packed_picture_test` lets the card read them: BC7 is the same to the byte.
  `engine_pack_look FOLDER MODEL.glb` shows what becomes of the pictures in a model. `engine_convert` packs all pictures of a model so (`view/packed_texture.hpp`), the `.shape` file keeps only that, and both of the card's ways to draw give it to the card
  as it is. Normals are two layers of BC5: x and y, whose z the shader works out, and how uneven they were where a smaller size has lost it; shade alone is BC4. A `Relief` is packed in the file only: on the card its four numbers stay four bytes.
  A card that cannot read these formats gets four bytes a point (`engine_card_packed_texture_test` refuses them).
- **A corner takes 28 bytes on the card** instead of 48 (`CardCorner` in `render/packed_corner.hpp`, `corner.glsl`): normal and the way of a picture are folded onto a square, off by 0.004 degrees (the normal) and 0.008 (the way of a picture) at most. Places stay floats, so corners that bones or a game
  move lie as all others do. `engine_convert` also puts triangles in the order that costs the card the least (`order_triangles`).
- **Bricks, stones, planks, concrete and plaster are worked out, not photographed** (`view/coverings.hpp`): a picture and its relief, for shapes as they are and
  for cells through `add_as_pattern()`. A pattern only makes lighter and darker, half the light on average, so a wall keeps the colour that the game gave
  it (`engine_coverings_test`). Only `adapter/` knows which blocks wear which. Cost: a street full of walls at 1920 x 1080 took 5.2 ms and now takes 5.8,
  on the Radeon 780M.
- **A wide shadow map is drawn in portions.** It holds millions of triangles, which would take 5 to 8 ms of one picture. So each picture
  draws at most 400 000 of them on a spare sheet, and the map moves there when it is ready. Only when the eye has left a map's reach
  (at the start, or after a jump) it is drawn whole and at once.
- **What moves has shadow maps of its own.** Three small ones, drawn anew for each picture, so the land's maps stay as they are when
  someone walks. A point looks there only where something moving could darken it. The other way, to copy the land's maps and draw the
  people on top, took 1.06 ms for the copy alone. The first of the three reaches only 6 m from its middle and is four times as fine as the
  next (1/128 m): things stand at any angle, and an edge aslant of the map's rows shows its texels as teeth. It costs 0.14 ms of 3.1 in the
  lab's "House without cells", 0.02 ms in the city, and 4.5 MB. `engine_shadow_models_test` follows the edge of a board at 24 angles.
- **What stands still says so.** Houses and trees of triangles used to be drawn into the three small maps for every picture. With a number in
  `ShapeGroup::stays` they lie in the land's maps, which last until that number changes: 0.8 ms where it was 5.9 in the lab's "Street after rain".
  `engine_shadow_staying_test` compares both ways.
- **Leaves are drawn twice.** They lie many deep, and each layer used to be lit before the next one hid it. Now the first time leaves only its
  depth (`shape_cut.frag`), and the second time the card lights only what is still seen.
- **All shapes say first how near they are.** `Shapes::draw_ahead` draws whole shapes with a program that lights nothing (`only_depth.frag`), and then only
  what lies at that very depth gets its light. Before, a road was lit in full and then covered by the cars on it. With that, and with mirrors that search
  less where the result is blurred or hardly seen, the lab's street after rain with eight cars and nine people went from 21.2 to 14.0 ms at
  1920 x 1080 on a Radeon 780M; five of six other scenes stayed equal or got faster, by up to 0.9 ms, and one got 0.15 ms slower.
- **Ground of triangles pushes only where it sticks out.** Else a crate that slides over flat land would trip over every seam, because one
  triangle's edge looks like a step. So an edge or a corner may push only if the surface does not rise beyond it, as in Box2D and Jolt. Such
  ground has one side: what comes from below passes. Of many points of contact four stay, those far out and deep.
- **A game can ask the world what is where.** `World::first_on()` tells what a line meets first, or with a radius what a ball meets that flies
  along it; `meet()` what a box, a ball or a capsule would touch at a place. Both take the layers that count (`Setup::layers`, 32 kinds as the game
  likes) and a body to leave out. The ways are calculated, not tried in small steps: 2601 lines and balls end within 0.01 mm of the surface, also 300 km from
  the middle (`engine_ask_test`). Among 2000 bodies a line takes 11 us, because it looks at each of them once.
- **Joints give a little, on purpose.** A joint (`rigid/world/joint.hpp`) is solved with the contacts, in the same rounds, and pulls back what is off like a
  damped spring. Joints that do not give at all were tried: a chain of thirty links, struck once, flew to pieces. The price: with twice a link's
  weight at its end such a chain gets 2 % longer when it swings, with twenty times 7 %. A rope joint beside it, from the first link to the weight, brings
  that below 0.1 %. Three welded boxes hang 1.5 cm lower at their end, six 22 cm: what should be stiff is better one body. A pendulum
  swings as the formula says, to 0.0001 s, and after a minute as wide as at first (`engine_joint_test`). A joint breaks when it has to pass on more newtons than
  `breaks`, or more newton metres than `breaks_turning`; `World::pull()` and `World::turning()` say how much that was in the last step. A blow counts as if it
  lasted a sixtieth of a second. Before, the eighth of a step in which it fell decided: the same blow was 30 N or 1811, and is now 414 in each of them.
- **A person who falls is sixteen bones, and no joint of theirs bends further than ours.** `person()` (`rigid/people/doll.hpp`) makes the plan from the
  tables that engineers of movement use, for any height and weight, and `add()` puts it into the world. A shoulder, a hip or a neck is a ball joint
  with a cone in which the bone may lean and a limit to how far it twists about itself; elbows and knees are hinges that do not go back. Each joint
  brakes a little, or a body would fall like a cloth. In 60 falls down stairs the worst joint opens by 20 mm for a blink in half of them, 34 mm in
  nine of ten and 72 mm at most, a hand against an edge; all lie still at the end. Fourteen who fall onto one another open none by more than 57 mm
  in twelve tries, and a small steel ball of 150 m/s neither flies through a chest nor tears it off (`engine_doll_test`, `engine_ball_joint_test`). Three
  things made that possible. What has joints is cut into eight parts a step and not four: that helps more than going over all joints more often,
  and costs less. The joints have the last word over the limbs of the same person. And what is stopped at a wall slides on along it: a
  hand that hung on the edge of a step was held in the air while its owner fell on. The price: a hundred people in one heap take about 25 ms a
  step while they move, on any number of threads, because all that touches is solved in one row; heaps apart from each other share the threads.
  Try it: `scripts/lab.sh --scene "Falling people"`.
- **A car is one body, and its wheels feel for the road.** Wheels as bodies of their own would have to be tiny and stiff beside a heavy car, which is
  what solvers are worst at. So each wheel (`rigid/vehicles/car.hpp`) sends five small balls down along its lower half, which finds a kerb before the hub is
  over it, holds the car up with a spring, and pushes along the road as hard as its tyre holds: Pacejka's "magic formula", which grips best at 12 %
  slip and less when it slides. The formula is solved for the end of the step, not its beginning, or a light wheel would spin and stand by turns.
  `engine_car_test` holds it against the textbooks: the weight on each axle by the lever's law, from 105 km/h to a stand in 44.5 m where all grip
  would need 43.1, a circle of 10.23 m where the steering's geometry says 10.22, the motor's power found again in air, tyres and speed to 1.4 %. A
  car whose middle is low slides in a bend, one whose middle is high tips over. Brakes and motor keep their grip (ABS and traction control) unless
  the plan says no. What a car drives over feels its weight, and falls asleep and wakes with it (`World::lean`). A hundred driving cars take about
  2 ms a step; at first it was 8, until the search for the tyre's push got a better method and the wheels stopped as soon as they agree. Not yet: tyres
  know no rain and no wear, and a wheel is stopped by what is below it, not by a wall beside it: the body meets that first.
  Try it: `scripts/lab.sh --scene "Cars"`, then C to sit in and W A S D.
- **Cloth, nets and jelly are points held together by the stiffness of a true material.** `SoftBody` (`rigid/soft/soft_body.hpp`) takes a plan of points, ties
  and tetrahedra; `cloth()`, `soft_box()` and `soft_ball()` (`rigid/soft/soft_plans.hpp`) make one from numbers that a table gives: kilos a square metre, newtons a
  metre, pascals. Each step is cut into 16 small ones that look once at every tie (Macklin et al., "Small Steps in Physics Simulation", 2019), and jelly keeps its
  volume (Macklin and Mueller, 2021). Against the formulas (`engine_soft_body_test`): a hanging cloth and a hanging bar of rubber get as much longer as they
  should to 1 in 20, and a level sheet falls through the air at 1.66 m/s where the formula says 1.65. Bodies feel it too: a net sags under a crate, holds it,
  and all of it falls asleep. A small step hands a pull on only from one point to the next, so a light strip under 1 kg was torn
  apart; now a third of the stiffness lies in ties over 4 cells and a third in ties over 16. What inner friction there is acts on the speeds
  alone: mixed into the ties, as the books have it, cloth hung down by up to half too much. Still weak: 20 kg on a strip that weighs a
  quarter of a kilo stretch it four times too far with 16 parts and a quarter too far with 64. It feels neither itself nor another soft body, and
  a ball smaller than its cells slips through. Twelve bodies of 3000 points together cost 4.3 ms a step on one thread and 0.94 on eight.
  Nearly all of it is ties, and eight that share no point are solved at once (`rigid/soft/eights.hpp`); the result is that of one after another, to the last bit.
  Try it: `scripts/lab.sh --scene "Cloth and jelly"`.
- **What breaks, breaks where the forces say.** `Breakable` (`rigid/breaking/breakable.hpp`) takes a plan of solids and seams, each seam with the strength of its
  material in newtons a square metre. While it holds it is one body and costs no more than one. After each step every seam is asked what it bears of the
  weight, of what lies on it, of blows and of its own swing (`rigid/breaking/stress.hpp`): each joint gives a little as a short beam would, the parts move until all
  forces cancel out, and the answer is that of the beam formulas (`engine_break_test`: a beam that sticks out to 1 in 100, one held at both ends to 3 in 100;
  a plank that may be 3 m long holds at 2.8 and snaps at 3.2). The seam that bears too much opens, the others take over or tear in turn, and what hangs together
  no longer goes on as bodies of its own, which can break again. The equations are solved exactly, once (a sparse Cholesky of 6 x 6 blocks, fewest neighbours
  first); after that a new load costs 0.1 ms for 356 parts, and a seam that opened a few rounds of conjugate gradients. The rounds alone, without it, needed 250
  for forty thin boards.
  A seam that bears a third of a blow passes on a third of it. So when something breaks, only that part of the step counts, for it and for all
  that touch each other there (`World::undo`). The first version took back single pushes, but the ground kept its answer to them: a scaffold that fell got 7900 of
  its 21,000 J back from nowhere and threw boards higher than it had ever been. Now it is never more than before. `cut()` is a saw, `take_out()` somebody
  who mines a block, `broke()` tells sounds and splinters where. A watchtower of 459 parts takes 0.16 ms a step on average and 5.3 in the
  worst, when both legs are gone. Not yet: beams break only at their seams and do not bend before; a blow is as long as the plan says and not as the two
  materials would have it; the strengths in `breakable.hpp` are round numbers of what is usual and were not measured on true joints.
  Try it: `scripts/lab.sh --scene "Timber tower"`, and Tab to see in colours what each part bears.
- **Slider, hinge and motor are true enough to steer by.** A cart on a rail keeps a pole upright (`tools/lab/cart_and_pole.hpp`). The pole swings in
  1.943 s and by the formula in 1.942. Its keeper knows only weights and lengths, as someone would measure them, and works out from them how to answer
  (LQR); ten seconds later the pole is less than a ten-thousandth of a degree off. It stands a blow of 1.5 N s on its end, and after a harder one it swings
  itself up again in 4 s (`engine_cart_and_pole_test`). The keeper sees four numbers and answers with one, so something outside the program can take its
  place; how that is connected is not built. Try it: `scripts/lab.sh --scene "Pendulum on a cart"`.
- **What bends is drawn finer than it is reckoned.** `SoftLook` (`view/soft_look.hpp`) lays a smooth surface over the points (Loop's subdivision: each time finer,
  four times nearer to round), gives cloth a back and a rim, and works out where each corner looks. `Painter::change_shape()` then moves the corners of
  a shape that the card has already. The card keeps those of the picture before, so edges smoothed over time leave no trail.
- **Something fast must not be stopped by what it only passes.** A contact looks ahead by as much as a body will move, and pushes as if there
  were an endless flat wall. That keeps a shot from passing through walls, but it also threw 38 of 84 shots off their way beside a post that they
  would have missed. So for what is still far away `World::flies_past` looks first whether the two meet at all (`engine_rigid_test`). With
  ground of triangles this is not looked at yet: a shot close past the edge of a cliff may still be pushed.
- **A zone pushes nothing and only tells.** `Zones::look` gives after each step who came and who went (`rigid/effects/zones.hpp`). Whoever is so fast
  that they fly in and out within one step does both. Who is inside goes only when they are a centimetre out, or a crate that trembles on the edge
  would come and go all the time. Try it: `scripts/lab.sh --scene "Zones"`.
- **No steady force drives a body through a wall.** What `World::carry` will do to the speed of a body in a step is known before, so the search for contacts
  counts on it: a cube of 1 g that 10 N push is far behind a wall one step after it stood still. And since such a force comes back step after step, the
  middle of a body that it presses on never goes more than half of the way that is left to the wall. With up to 1000 N on 1 g, a step cut into 1 to 16
  parts, at boxes and at ground of triangles none gets through (`engine_rigid_forces_test`). What it does not promise: contacts are springs, and from about
  200 times its weight on such a cube sinks in visibly before it stops.
- **Scenes that nobody would think of are played too.** `engine_rigid_scenes_test` throws together bodies from a grain to a house, joined, struck, woken and taken
  away in the middle, and looks only at what holds of every scene: finite numbers, no energy from nowhere, nobody through the floor or deep in another, the same
  end on 1 and 16 threads. It found that two boxes on a hinge or a slider drove themselves through empty space (252 times the energy of the beginning in ten seconds), that a
  ball joint with limits did so when its bone leaned backwards (1055 times, `engine_joint_test`), that a sleeper struck from a hair away slept on with that
  speed (`engine_rigid_test`), and that what bounced on several corners at once rose higher each time. All four are mended. Not mended: what spins by more
  than about half a round within a step and strikes something may gain energy without end, one in twenty scenes with up to 300 m/s. To reckon anew in each
  part how hard such a body is to push mends most of them, but then two of 432 fast pairs go through each other.
- **A safe may stand on a cardboard box.** A contact is a spring that fits the lighter of its two bodies, and the load gets through a light one in steps as small
  as that is. So a crate sank 12 to 15 cm into one that weighed a 200th of it, and crushed it flat from a thousandfold on. What lies between the ground and its load hardly
  moves, so nobody can tell how hard it would be to move: it is made as sluggish as a twentieth of what rests on it, which weighs nothing. Now each gives by 8 mm under 20
  times its weight and under 100,000 times, also if the load fell on it from a metre (`engine_rigid_test`), and it costs nothing. The price: what rolls on very light
  rollers speeds up by as much as 5 % less (measured: 1.3). More rounds were tried first, only where something sank in: each time that a step was cut finer the springs
  got stiffer under their load and threw it up. It does not help what is pressed on by `World::carry` or a joint's motor, or lies on something without gravity.
- **A body may spin as fast as it likes, up to a limit that the world tells.** More than an eighth of a round at once cannot be turned rightly, so until now
  everything was slowed to 188 radians a second, in secret. What is faster is now turned in up to 16 goes, which is enough for 3016; `World::slowed()` counts whom
  the last step had to slow even so. Two faults came to light that the limit had hidden. A tumbling plank with 100 radians a second took energy from nowhere:
  now it keeps it to 0.2 % in ten seconds, up to 2900. What has joints is slowed from 754 on, with eight parts a step: joints are solved once in a part, and what
  turns farther meanwhile drove them (`engine_rigid_scenes_test`, scene 13). And fast balls whirled each other ever faster from 2 m away (`engine_rigid_forces_test`).
- **A force wakes what sleeps, but not for ever.** `World::carry` on a sleeping body used to do nothing, and said so only in a comment. Now it wakes the body, and
  one that its friction holds falls asleep again after half a second. From then on the same force in every step, to 0.1 m/s2, lets it sleep: what changes less would
  not keep it awake either. Pools, cars and nets leave sleepers alone, so they push with `World::carry_awake`, which is not compared: else a crate afloat in a
  breeze would miss its lift as soon as it slept, and wake for ever. What they push a sleeper with is kept until the end of the step: if something else wakes it
  meanwhile, it has its lift at once, where it used to fall for one step (`engine_pool_test`). Whoever stops adding a force under which a body fell asleep has to call `wake()` (`engine_rigid_forces_test`).
- **An explosion pushes what it can see.** `explode` (`rigid/effects/explosion.hpp`) cuts each body near it into patches of up to 25 cm (a large box
  into at most 8 by 8 on a side), and pushes in each that faces the blast with nothing between. So a wall shelters, what is hit low tips over, and
  light things fly farther, without a rule for any of it. The push on a square metre falls as 1 / distance, as in open air. What it does not do:
  a real blast also bends round corners and is thrown back by walls. It says how much of each body was seen, which a game can use for harm.
  Among a thousand crates it takes 6.8 ms on one thread and 1.5 ms on eight, once. Try it: `scripts/lab.sh --scene "Explosions"`.
- **Smoke, fire, dust and sparks** are puffs: soft balls without an edge, which a game puts into `picture.puffs` each frame (`view/puff.hpp`).
  Noise pushes their surface in and out, so each looks like a heap of lumps; the seams between these are thinner and, in a fire, hotter. The
  sun lights them from its side and throws the shadows of solid things on them. How hot soot of a given heat glows is Planck's law. With smoothing over
  time they are drawn after the scene and end softly where they meet something; without it they are part of the scene and end there with an edge.
  `show_blast` (`view/blast.hpp`) makes a whole explosion of up to 600 of them: flash, fire that turns to smoke, dust, burning pieces and
  sparks. More explosive makes a cloud that is wider, thicker, and hangs in the air for longer. That costs an AMD Radeon 780M 1.5 ms of each picture at 1920x1080 (median over a whole
  explosion that fills a third of it; at most 2.2; it was 4.7 while each pixel asked for the sun's shadow, now only the corners do).
  Try it: `scripts/lab.sh --scene "Explosions"`. Not yet: lamps do not light smoke, smoke throws no shadow, and it is not in mirrors.
- **What weighs less than water floats, and as deep as its weight says.** `Pool` (`rigid/effects/pool.hpp`) cuts out the part of each body that is under
  water, exactly for boxes and balls and to about 1 in 100 of its length for capsules, and pushes up in its middle as hard as that much water weighs. All
  the rest follows without a rule of its own: a raft leans under its load, and a square log half as heavy as water turns until an edge points down
  (Archimedes' limits are 0.21 and 0.79). A body drags half as much water along as it takes the place of, so what falls in is slowed at once
  by the slap, and a cork let go starts slowly. A sinking ball reaches the speed that the formula of drag gives to 1 in 50. Very light things
  would hop for ever at 60 steps a second, so their lift is taken at the end of the step. The surface stays flat: no wave comes from a
  body, and none lifts one. A thousand bodies cost 0.3 ms a step. Try it: `scripts/lab.sh --scene "Floating"`.
- **Water shows what lies in it, whatever that is made of.** The depth behind the water comes from a small pass before the picture, into which land,
  models and shapes are drawn. (Until the pool there was only the land in it, and a game without cells had water without a ground.)
- **What stands about costs nothing.** A world has thousands of things that never move or that sleep, and few that are awake. So those that rest lie in a tree of
  boxes (`rigid/world/box_tree`): two of them share the 64 bytes that the processor fetches at once, and of 100,000 a short way passes a dozen or two, in a third
  of a microsecond. Those that are awake lie side by side in a row by where they begin (`rigid/world/box_row`); from one step to the next hardly any overtakes
  another, so tidying it up costs less than to move leaves of a tree. A step with 100 crates among 20,000 posts took 2.5 ms and takes 0.06, and a ball's way
  through a world of 400 boxes is found 3 times faster. The answers are the same as if everybody were asked (`engine_rigid_world_ask_test`), and bodies end where
  they did before, to the last bit. Measure it: `build/engine/engine_rigid_test bench`.
- **What does not change is worked out once.** Where a contact has got to depends only on how far its bodies have turned, and they turn once in each part of a
  step; it was worked out ten times. Kept beside the contact, it made towers of boxes a third faster, with the same result.
- **Who walks is no body.** A body gets where pushes send it, and one that walks would slip, tip over and bounce. So `rigid/people/walker` asks
  what is near, takes each thing as a plane that it may not pass, and slides along those. That is how Jolt's CharacterVirtual does it. A step
  is up, ahead and down again, and counts only if there is a higher floor at the end. The edge of a step is no steep slope: a small ball
  feels for the floor under the foot.
- **Ladders and water are told to the walker, not found by it.** They are no bodies: a ladder is an upright strip, water a box, and whoever moves the
  walker says in each step which are near. So the same few lines serve a rope, vines or a lake. In water it floats by Archimedes with its eyes out; if
  something is in its way it first feels whether there is a place to stand above, also round a rim that sticks out, and only then pushes up.
- **What moves under a walker counts at once and whole.** Its own speed is the one against the ground. When it took on the ground's speed little by
  little, as it does its own, it slid 2.6 m outwards in two turns of a turntable; now 0.000 m (`engine_rigid_walker_ways_test`). In the air the
  ground that it left still counts, so whoever hops in a train comes down where they stood. Try it: `scripts/lab.sh --scene "Climb and swim"`, and C
  to walk there yourself.
- **Land may bend into its own light.** A triangle in a hollow rises above the plane of the next one, and in the shadow map it looked like
  something that stands in the light: dark stripes on every slope. The flat side of a triangle and its smooth normal tell together how the
  surface bends on, and so much of it is forgiven. On what is flat that is nothing. `engine_card_shape_test` draws rolling land with and without.
- **A shadow map is a floor plan.** The land is slid along the sun's rays down to the ground. So the edges of blocks run along the
  map's rows, and the edges of their shadows are straight lines without teeth. It also makes the test for a wall's own shadow exact.
- **Maps move by whole texels, and are drawn only when they must be.** An edge stays where it is while you walk, and most
  frames draw no map at all. At most one is drawn in a frame, unless one is missing.
- **Shadows can be switched off for a comparison.** `card_test` compares with the software painter, which has none. `shadow_test`
  compares shadows with rays, for every pixel.
- **Skirts between levels.** Where a fine section meets a coarse one, two rows of otherwise hidden faces close the crack.
- **Water has no skirts, but the same height in all levels.** A coarse cell is full or empty, so its top was up to metres beside the real
  surface, and its skirt was a line across the river. Now each region remembers how high its water stands in every square of 32 m
  (`WaterTops`), and the coarse levels lay their surface there. They hide the bed, so near water lets one see less and less of it before they begin.
- **The eye's place in doubles, the rest in floats** counted from the eye. Victoria is so wide that floats alone would shake.
- **Same result on any number of threads.** Each job writes only its own place. Tests compare one thread with many.
- **Plain structs and functions.** Only what has more than one maker has virtual functions: `Painter`, `Window`, `WorldSource`, `CellRules`, `Game`, and what
  stands for the machine in `app/loop`, so that a test can play it.

## What comes next, in this order

1. **Window, input and frame loop.** Done: `card/sdl_window`, `app/`, `tools/play`.
2. **Graphics card.** Done: `card/card_painter`.
3. **Camera and walking.** Done: `physics/walker`, and `view/flight` for flying through walls.
4. **Loading round the player.** Done: `view/world_loader`.
5. **Physics.** Done for upright boxes: `physics/`.
6. **Light and textures.** Done: `view/daylight`, shadows of the land and of what moves, `view/sun_view` and `card/shadows`, corners, `voxel/corners`, patterns of materials, `view/texture`, and lamps, `view/lamps` and `view/land_light`.
7. **Things that move.** Begun: `things/`, `creatures/`, `sound/`.
8. **Changing the world.** Done: `change/`, `view/land_changes`.

## Measured

On this computer (16 threads), release build, a region of 512 x 512 m:

| | City (0,-1) | Suburb (14,12) |
|---|---|---|
| File: this format, and the older one of `src/core` | 5.4 MB, 10.4 MB | 0.76 MB, 1.2 MB |
| Load: this format, and the older one | 5.7 ms, 130 ms | 2.0 ms, 35 ms |
| Meshes of all five levels, 1 and 16 threads | 440 ms, 73 ms | 121 ms, 19 ms |
| Triangles at 1 m, 2 m, 4 m, 8 m, 16 m | 6.55 M, 781 k, 79 k, 14 k, 3 k | 704 k, 56 k, 14 k, 3 k, 1 k |

Walking, in the four city regions together (1024 x 1024 m), while other programs were running too:

| | |
|---|---|
| One cell, anywhere and beside the last one | 88 ns, 46 ns (unpacking its section first: 8.9 us) |
| What single cells need beside the 17.7 MB of packed ones | 3.7 MB |
| Making that ready, in an errand, for all four regions | 56 ms |
| A ray from someone's eye, up to 100 m | 2.8 us |
| A step of one player's hands, alone and with 100 bodies near | 1.7 us and 3.3 us on average; 14 us and 18 us for all but one in a thousand, on a busy machine |
| A step of 10,000 walkers on 1, 4 and 16 threads | 23.7 ms, 7.1 ms, 2.6 ms on average; 50, 30, 14 ms at worst |

A snapshot (`render/`) on one thread, with 300 meshes and 80 materials in every mixture, which makes 8,000 and 24,000 runs; `build/engine/engine_snapshot_bench` measures it:

| Instances | Filling it | `order()` | The same keys with `std::sort`, without making them | All counted from the eye |
|---|---|---|---|---|
| 10,000 | 0.08 ms | 0.17 to 0.25 ms | 0.30 ms | 0.06 ms |
| 100,000 | 0.9 ms | 2.2 to 3.2 ms | 4.2 ms | 0.8 ms |

What the processor does for one picture of 10,000 things that all move, with 300 meshes, 80 materials and 8 pictures, which are 3,012 calls to the card either way;
`build/engine/engine_renderer_bench` measures it. Middle of 120 pictures, six runs in turns, the card waited for in between:

| | Telling what there is | `draw()` | `draw()` with the sun's shadows |
|---|---|---|---|
| `CardPainter`, lists kept by the game | 0.1 to 0.4 ms | 4.3 to 4.8 ms | 5.4 to 5.6 ms |
| `CardRenderer`, a snapshot | 0.1 to 0.25 ms | 5.1 to 5.4 ms | 6.3 to 6.5 ms |

The difference is sorting, and gathering what lies in the order of the snapshot. Most of the rest is SDL's and the driver's work for each call.

Of the city's 6.55 million triangles, 59 % belong to closed rooms, which nobody outside sees except through a window, and
46 % to small shapes (much of them the furniture in those rooms). Joining faces of different blocks would save only 10 %. In
the suburb 41 % is grass. So the next savings are: rooms in a part of their own, drawn only when near; grass as two crossed
pictures. (A third is done: a rectangle takes 16 bytes on the card and no longer 32.)

The graphics card, a Radeon 780M that shares the computer's memory, at 1920 x 1080 with four samples and a view of 2 km. Other
programs ran beside it. "Alone" is a picture asked for and waited for, half of them quicker than this:

| | Alone, 4 samples | Alone, 1 sample | Triangles | Difference from the software painter, of 255 |
|---|---|---|---|---|
| Street | 4.7 to 6.0 ms | 3.5 ms | 1.00 M | 0.52 |
| Overview at 40 m | 6.2 to 7.7 ms | 3.8 ms | 0.97 M | 0.55 |
| Far, from 180 m | 5.5 to 7.2 ms | 3.3 ms | 0.73 M | 0.66 |
| Straight down from 300 m | 7.1 to 9.5 ms | 4.4 ms | 1.10 M | 0.83 |

Of this the processor needs 0.3 to 0.5 ms. The first picture comes 0.5 to 1.1 s after the start, full detail after 1.6 to 2.3 s, and
134 MB are set aside on the card for the meshes of the land; its pictures, shapes and shadow maps are not in that number. In the 36 regions
of `fly.sh`, someone ran from the station up Swanston Street to RMIT, 1.2 km in 175 s, at 1920 x 1200: 6.8 ms a frame, one in a hundred
longer than 17.7 ms, the longest 56 ms. No picture had a gap or anything too coarse, with at most 372 MB of world in memory.

### Changing the world

`engine_change_bench build/regions 1920,1080,2048`, view 2 km, 60 pictures a second, 20 times each, the worse of two runs, on a
laptop (Radeon 780M) that was busy with other builds (load 16):

| Changed at once | Seen after | In the frame: deeds + end of step | Longest frame |
| --- | --- | --- | --- |
| nothing | | | 14.8 ms |
| one block | 1 frame | 0.3 + 0.4 ms | 14.5 ms |
| 1,000 blocks in one heap | 1 frame | 2.3 + 0.4 ms | 20.5 ms |
| 1,000 blocks as one deed | 1 frame | 2.7 + 2.3 ms | 37.9 ms |
| 1,000 blocks spread over 49 sections | 1 frame, 2 at most | 6.8 + 7.9 ms | 29.5 ms |

The goal was: under 2 frames, and no frame above 16 ms. The first is met except now and then, the second only for single blocks. What is
left is work in the frame itself: packing the changed sections, and copying the lists of sections of the regions they lie in.

### Saving, on the frame's thread

`engine_save_copy_bench FOLDER`, 40 saves each, on a laptop busy with other builds (load 31). "Work" is what the thread itself did; by the clock single
copies took up to 5 ms, and up to 2 ms even with one section, since others got their turn on the processor in between.

| Sections changed, of those in the save | Taking what is unsaved: usual | Work, at most | Noting a change meanwhile: work, at most | The errand beside it |
| --- | --- | --- | --- | --- |
| 1 of 1 | 0.02 ms | 0.04 ms | 0.04 ms | 10 ms |
| 100 of 100 | 0.02 ms | 0.04 ms | 0.03 ms | 44 ms |
| 1 of 2,000 | 0.32 ms | 0.64 ms | 0.03 ms | 17 ms |
| 2,000 of 2,000 | 0.28 ms | 0.53 ms | 0.41 ms | 488 ms |

### Fewer pixels, enlarged

The street, four samples: milliseconds a frame, and in brackets the mean difference to the picture with all pixels, of 255. Other
programs used the card too, so take the times as roughly right; the differences are exact.

| Pixels each way | 1920 x 1200, mixing | 1920 x 1200, FSR 1 | 3840 x 2160, mixing | 3840 x 2160, FSR 1 |
|---|---|---|---|---|
| 100 % | 4.9 | 4.9 | 13.7 | 13.7 |
| 77 % | 3.1 (1.04) | 3.9 (0.91) | 8.1 (0.60) | 12.4 (0.52) |
| 67 % | 2.6 (1.26) | 3.5 (1.08) | 6.8 (0.73) | 10.8 (0.62) |
| 50 % | 1.9 (1.94) | 2.6 (1.56) | 4.2 (1.14) | 8.9 (0.91) |

FSR 1 is nearer to the full picture than mixing in all four views and at all shares. It costs about 1 ms at 1920 x 1200 and 4 to 5 ms
at 3840 x 2160. So it is of no use today at 1920 x 1200: a frame takes 5 ms and the screen waits for 16.7. It begins to pay when a
frame with all pixels takes longer than the screen's beat, for example with shadows, or on a finer screen. Then 67 % should bring
a frame of about 20 ms under 16.7 ms at 1920 x 1200. At 3840 x 2160 77 % gains almost nothing, and 67 or 50 % is needed. That is why
the engine starts with 100 %. "Automatic" was tried at 3840 x 2400 with eight samples: 21.8 ms with all pixels, 15.9 ms on average
with the 67 % it chose.

## Known limits

- Panes that cut through each other are tinted in the wrong order on one side of the cut, and so may a long pane that stands aslant beside another thing: models and shapes that stand beside
  each other are sorted by their middle. What lies in another thing is right, as far as the box round that one says so: near the rounded end of a glass dome the eye may count as inside. Whether the eye in such a box is in the glass or in the air between walls is told by how much
  of its box the shape fills, more than a quarter or less (`filled()` in `view/shape.hpp`), and of what bends by a ball round it: very thick walls seen from between them are tinted twice, and a single skin of an odd, thin form is not seen from within.
  Of water 100,000 questions are asked for a
  picture at most; with hundreds of pools in view some panes behind them may come in the wrong order, and each pool takes about 0.1 ms among 10,000 panes. Glass that looks
  to one side and lies in more than four planes of one section is sorted as one. Smoke and sparks come after all panes.
  Debug lines come after the last water, so those behind a pane that stands behind water are not tinted by it. With glass all round, the order has been tried in a lab scene and in worlds of chance, not in a large city.
- True pictures (`still/`) show no smoke, no clouds, no water, no glow round lamps and no patterns on cells yet, and behind a body of glass lies a plain shadow where light would be
  bundled. What mirrors after a dull surface counts as a little rough, or single points of the sun would take hours to even out (`Rules::soft_spots`). About one ray in a million slips through
  between two triangles of a round room.
- SDL_GPU gives a program no clock on the card, so the times above include the way there and back. `tools/card_clock.cpp` measures without it.

- The city's creatures have no aim and find no way, though `minds/` and `ways/` could give them both: they go straight on until something stops them. A closed door is a wall until someone clicks on it.
- A figure turns in quarters and has no joints. `view/moving` can do both, and the graphics card draws its models, but the creatures do not use them yet.
- No test here cuts the power. SIGKILL ends the program, but the system still brings to the disk whatever it was given, in full. What is
  tested is that everything is brought to the disk in the order that a power cut asks for; a disk that says "done" too early can still
  break it. A single file that the disk spoils is replaced by the older one, and is then a save behind the others; the player is told.
- Sand does not fall, water does not flow, and nothing grows: only what a change touches directly follows it.
- A fence is as high as it looks, one metre, so one can jump over it. Water carries, but has no current.

- Occlusion knows only what the picture shows and what is within 2.5 m. It is told of each surface's light from around in a single number of 16 bits:
  exact where that differs from the rest in red or blue, less so beside green lamps. And it does not know the colour of what hides, so it takes grey:
  a white corner gets a little too dark and a black one not dark enough. Both would need the light from around in a picture of its own.
- Air is lit as if it were under the open sky, also in a closed room. In a dark one most of what the eye sees is that air, and there the soft
  shade hardly shows.
- The light of cells reaches 4 sections from the eye; beyond that, and where land is loaded only coarsely, rooms are as bright as if they had
  no roof. All cells that glow give light of one colour. The light of a change waits while the box moves on, up to 0.15 s in the city. Water in a dark room mirrors the sky
  wherever its look finds nothing in the picture.
- Debug lines do not follow the eye: with it they are as much too bright or too dark as the picture is changed.
- Lamps (`Picture::lamps`) throw shadows only if they ask (`Lamp::shadows`), and only the eight nearest; the light of all others goes through walls. The lamps of the city are not among them: they are
  cells that glow, and their light spreads from cell to cell (`view/land_light`), only near the eye. A deep room gets as much light from around as an open street.
- People and loose boxes throw shadows only up to about 80 m from the eye. At very close range the edge of a shadow has
  small teeth of 8 mm, because things do not lie on the texels as blocks do.
- Water and models of cells mirror only what the picture shows: not what lies outside it, behind something, or behind the eye. There they show the
  sky, or an even ground. Things with a shape also mirror the shapes that a game says surround them, in one box at a time; whatever moves is
  not in that, and of the lamps only the 16 nearest light it. How thick things are is a guess, 0.7 m, and 0.2 m at their rims. With `--smooth SAMPLES` what the picture shows is not mirrored at all.
- Waves are only slopes, painted on flat water: the shore has the steps of the cells, there is no foam, and what lies in the water is not
  bent. From a bank the far waves look like long streaks. An eye under water sees no water.
- When a player digs a new lake, far away it stands as high as its coarse cells, until its region is loaded again.
- While much land is loading, a shadow far away may have a hole for part of a second.
- Glass throws no shadow at all, not even a tinted one. Leaves have holes in their shadow only near the eye, further off it is whole.
- Beyond the last shadow map nothing lies in shadow. It fades out before, so there is no line.
- The software painter draws no shadows.

- Plants are boxes with holes, not crossed pictures. Shapes come from `src/render`, which simplifies some of them.
- A shape that a neighbour covers only partly is drawn whole. That costs a little time, but is never wrong.
- Only whole cubes darken the corners beside them; stairs, slabs, fences and glass do not. Figures shade only themselves.
- The shade of corners ends after one block, so the middle of a room is not darker than a street. A wall that steps back every metre still looks a little like
  a row of columns in the shade, though each step's shade is right.
- Coarse levels draw glass as solid, and thin walls get thicker with each level.
- Lines on a road and lamp posts vanish beyond the first level.
