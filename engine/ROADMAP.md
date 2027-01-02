# Roadmap of the engine

The product is a general 3D engine with an advanced physics simulator and good graphics, for games of any kind. The replica of Melbourne is its largest
test scene. The owner set this course on 29 December 2026. Every task is judged by one question: does it make the engine more general, more solid, more
physical or better looking? Physics and graphics carry equal weight.

[OBJECTIVES.md](OBJECTIVES.md) holds the technical goals in detail. The owner wrote it; its text is theirs and is not changed. A box there is ticked only
when a test or a measurement shows it, in the same commit. The order of the work is the one below.

## The steps

One step is finished before the next begins. "Finished" means that the test or measurement has passed on the owner's computer and the owner has seen it.

| Step | What is built | Finished when |
|---|---|---|
| A. A clean base | Fewer files that every branch has to change; then the open branches go in one at a time, first the foundations (heap, debug lines, profiler, log and handles, faults of the graphics card, key bindings, replay), then the pictures (sky, sun, corners, water, smooth edges) | All tests pass, with window and card, and at most three engine branches are open |
| B. The engine without the city | `app/`: window, painter, jobs, clock and main loop for any game. `engine_lab`: small scenes chosen from a list | The lab starts without any regions, and `engine_play` behaves as before |
| C. Rotation and transforms | Quaternion, 3 x 3 matrix, transform with a double-precision place, parents and children | Tests cover inverse, composition, the shorter way round and drift over a million steps; the walk tests end in the same places |
| D. Any model, with real materials | Models on the card, triangle meshes, a converter from glTF, textures, one surface function for blocks and models | A grid of spheres from rough to smooth and from plastic to metal looks right, and a model from Blender stands in the lab and in a street under the same light |
| E. Light that looks good | Light from the sky on everything, shadows of models, lamps, exposure, occlusion, reflections | Five fixed views have pictures that the owner has approved, within the card's budget at 1920 x 1080 |
| F. Rigid bodies | `rigid/`, a solver of our own: mass, spin, contacts, friction, stacks, sleep, fast bodies | The seven checks below pass in the lab and as tests |
| G. Advanced physics | Hinges, sliders, motors, springs, ropes, triggers, explosions, floating, ragdolls, a vehicle, soft bodies; then blocks that break loose | A wooden tower is cut through and falls, at a steady 60 frames a second |
| H. After that | Skinned animation, jobs that wait for others, culling on the card, scene files, an inspector, sound, particles, a second small game without blocks | Agreed with the owner when it begins |

The checks of step F: a falling body follows the formula; a stack of 10 boxes stays still for a minute and sleeps; a box slides 20 m over flat blocks without
hopping; a body at 100 m/s does not pass a wall one block thick; a scene ends in the same state on 1, 4 and 16 threads; a stack 300 km from the middle behaves
as at the middle; and it is measured how many moving bodies fit into the 2 ms for physics.

Agreed with the owner on 30 December, because the roads of the city look rough in every picture: blocks get textures, asphalt first, soon after
step E; and smooth surfaces for roads and hills, laid over the blocks as meshes, come before the vehicle of step G, which would jolt over each step.

The owner's reminder of the same day: **the engine is for other games than those of blocks as well.** Drawing can do that already: meshes, models,
textures, lamps, shadows and water need no block. Rigid bodies need none either: boxes, balls and capsules, at any slant, on ground of triangles with hills (`rigid/shapes/ground`), and a
walker that needs no block under the feet (`rigid/people/walker`). The smooth ground of step G is no layer over blocks alone, but ground of its own:
drawn, walked on and hit by bodies in a scene without a single block.
Whatever is built from here on is tried in a scene of the lab without blocks too, if it can be.

Bonuses are worthwhile extras that no step has to wait for. Each comes once the step that it needs has built its parts, and is tested like all else.

- After G: a pendulum on a cart, as a scene of the lab. The cart runs on a slider, the pole hangs on a hinge, a motor pushes. It shows that the three work
  together, and that they repeat exactly. First a controller inside the scene keeps the pole upright: idle, balancing, fallen, put back, idle again. Then the
  scene lets a program outside the engine do that: it gives out where cart and pole are and takes in a push, and without an answer the motor stops. What
  that program is, and how it is connected, does not belong in this repository.
  **The first part is built** (`engine_cart_and_pole_test`, and the scene "Pendulum on a cart"): it is swung up, balances, is struck, falls and is put back. The
  door for a program outside is not.

Built before these steps, on the way to the first small game: world storage, region files, detail levels and loading; the window and drawing on the graphics
card; walking; placing and removing blocks, a menu and saving; creatures.

## How far each step is

Marked against "done when" in the owner's message of 29 December. A box is ticked only when a named test or a measurement has shown it; a step is
finished only when the owner has seen it as well.

**C. Rotation and transforms**
- [x] Quaternion, 3 x 3 matrix, and a transform with a double-precision place, in `base/rotation.hpp`; `Placement` moved down to `base/` (`engine_rotation_test`)
- [x] Tests cover inverse, composition, the shorter way round, and drift over a million steps: 0.0001 radians (`engine_rotation_test`)
- [x] `Pose` holds a quaternion, and walkers and creatures go on as they are: they steer by a compass angle of their own (`engine_things_test`, `engine_figures_test`)
- [x] Parents and children, parents first, the same on 1 and 7 threads (`things/family.hpp`, `engine_family_test`)
- [x] The existing walk tests end in the same places: `engine_walker_test`, `engine_creatures_test` and the lab's pictures pass unchanged

**D. Any model, with real materials**
- [x] Models of boxes with joints on the graphics card, turned any way, in many colours, with glass and lamps: the same picture as the software painter's (`engine_card_test`). They throw shadows on the land, on each other and on themselves, right to the pixel but for soft edges (`engine_shadow_models_test`)
- [x] Meshes of triangles beside the rectangles of the blocks, turned, tilted and stretched: a cube of triangles gives the same picture as the same box, with its shadows, and they hide each other rightly (`engine_card_shape_test`); balls and rings are made in code (`engine_shape_test`)
- [x] A converter from glTF 2.0 to a packed file of our own (`engine_convert`): it puts everything in its place, with colours, metal, roughness and light of its own, and tells what it leaves out. 4000 files damaged at random are read or refused, never more (`engine_gltf_test`, also with the sanitizers)
- [x] Textures in arrays, with mipmaps made in linear light, and anisotropic filtering: black and white points far away are as bright as plain grey, stripes on a floor stay sharp at 25 m, and layers never mix (`engine_card_texture_test`, `engine_texture_test`). A model from a file brings its picture of colour, PNG or JPEG, the right way up (`engine_gltf_test`, `engine_lab_model`); those of roughness, metal, glow, shade and bumps are drawn point by point (`engine_card_maps_test`)
- [x] One surface function for blocks and models: GGX, Smith, Schlick, Lambert. No surface gives back more light than it gets, and white ones lose none, to 3 in 100 against the exact sums (`engine_surface_test`); card and software painter agree (`engine_card_test`)
- [x] A panel in the lab for materials and lights: Tab shows knobs for the sun and for a ball. A mouse played by the test turns them, clicks on the panel never reach the game, and another sun gives the same picture as if it had always been there (`engine_panel_test`). Made with Dear ImGui, which the owner allowed on 30 December for developers' tools; no game has it (`engine_layers`)
- [ ] The lab shows a grid of spheres from rough to smooth and from plastic to metal, and a model from Blender stands there and in a street under the same light (the spheres and a chair from Blender stand in the lab: `engine_lab_scenes_1` to `_4`, `engine_lab_model`; the chair stands in a street of the city too, on the ground and with its shadow, in a picture by `MODEL=chair.shape MODEL_AT=X,Y,Z,DEGREES engine_card_look`: still to be seen by the owner)

**F. Rigid bodies** (`rigid/`, all measured by `engine_rigid_test`; begun before D and E at the owner's wish of 30 December)
- [x] A falling body follows the formula: 19.66 m in 2 s, the formula says 19.62
- [x] A stack of 10 boxes stays still for a minute and sleeps: not a hair to the side, 5 mm lower at each joint, asleep after 1.05 s
- [x] A box slides 20 m over flat blocks without hopping: 24.44 m, the formula says 24.46
- [x] A body at 100 m/s does not pass a wall one block thick: 126 throws, straight and at a slant. Nor do two that fly at each other at 100 m/s each: 432 meetings
- [x] The same scene ends in the same state on 1, 4 and 16 threads: 1000 bodies, to the last bit. Threads share out groups that do not touch, so one single big heap still runs on one thread
- [x] A stack 300 km from the middle behaves as at the middle
- [x] How many moving bodies fit into 2 ms: in towers of 5, all awake, about 900 boxes on one thread; 2000 take 1.6 ms on four and 1.1 ms on eight
- [x] All of this can be seen in `engine_lab`, in the scenes "Tower and ball" and "Slope and wall", which also check it

**G. Advanced physics** (all built; the owner has still to see it)
- [x] Hinges, sliders, motors, springs and ropes, also welds, ball joints, limits, and joints that break: pendulum, spring and motor follow their formulas, and it all ends the same on 1 and 16 threads (`engine_joint_test`, and the scene "Joints", which has no cells and checks itself)
- [x] Triggers: zones that notice who comes and goes, at 1000 m/s as well, and the same on 1 and 8 threads (`engine_zones_test`, and the scene "Zones", which has no cells and checks itself)
- [x] Explosions: as hard as the formula says to 1 in 100 for a crate, nothing behind a wall or a hill, half behind half a wall, and the same on 1 and 8 threads (`engine_explosion_test`, and the scene "Explosions", which has no cells and checks itself)
- [x] Floating: each body as deep as its weight says, drag and the first moment by the formulas to 1 in 50, a square log that turns onto its edge, a raft that leans, and the same on 1 and 8 threads (`engine_pool_test`, and the scene "Floating", which has no cells and checks itself)
- [x] Ragdolls: people of sixteen bones whose joints lean and twist only as far as ours, 60 falls down stairs with 72 mm at the worst joint for a blink, 14 people onto one another with 57 mm, all still in the end, and the same on 1 and 8 threads (`engine_ball_joint_test`, `engine_doll_test`, and the scene "Falling people", which has no cells and checks itself)
- [x] A vehicle: springs, tyres that slip, gears and brakes that keep their grip; stopping, turning, climbing and tipping over by the formulas, over kerbs and a gap, and the same on any number of threads (`engine_car_test`, and the scene "Cars", which has no cells and checks itself)
- [x] Soft bodies: cloth, nets and jelly that stretch, sag, bend and fall as the formulas say, carry crates, sleep, and end the same on 1 and 8 threads (`engine_soft_body_test`, `engine_soft_look_test`, `engine_card_shape_test`, and the scene "Cloth and jelly", which has no cells and checks itself)
- [x] Blocks that break loose: a wooden tower of 459 parts is cut through and falls, at a steady 60 frames a second (worst step 5.3 ms, picture 3.5 ms at 1920 x 1080). Its seams bear what the beam formulas say, nothing gains energy when it breaks, and it all ends the same on 1 and 8 threads (`engine_whole_test`, `engine_break_test`, and the scene "Timber tower", which has no cells and checks itself)

## Rules

- There is always a version that runs. Work comes in small pull requests.
- A feature is added only when a game or a scene of the lab needs it.
- The failing test or the scene in the lab comes first.
- Every part is tested, and speed is measured before anyone tries to improve it.

## Architecture

What large commercial engines rely on, what we have of it, and when the rest comes. The owner asked for this on 29 December 2026: the engine is to be
robust and comprehensive. Each part is built when its step needs it, and measured before and after.

| Idea | Known from | Here | When |
|---|---|---|---|
| Strict layers: the core knows nothing of a game | nearly all | Yes, checked by a test (`tests/layers.cmake`) | done |
| Fixed simulation step, drawing in between | nearly all | Yes, `base/fixed_steps` | done |
| Work spread over all threads | Naughty Dog, Unity | `base/jobs`, `base/errands`. Jobs can wait for others (`run_after`). Missing: priorities | H |
| World loaded in pieces, with levels of detail | Unreal (World Partition) | Yes, `view/world_loader`, within a fixed amount of memory | done |
| Many draws in few calls to the card | most | Yes, indirect draws from shared buffers | done |
| Things as plain data in tables (ECS) | Unity (DOTS), Unreal (Mass) | Yes, `things/`; `creatures/` walk with it | done; systems that say what they read and write come with the jobs that wait for others |
| Built-in profiler, always on | Unreal (Insights) | Yes, `base/profiler` | done |
| Record and replay of what a player did | id Software (demos), fighting games | Yes, `base/recording` and `app/record` | done |
| Changes to the world as one list | games with multiplayer | Yes, `change/` | done |
| Textures and models prepared beforehand, exchanged while running | Unreal, Unity | No | D |
| Render graph: each pass says what it reads and writes | Frostbite | No. A few passes in a fixed order suffice today | E, once there are more than about eight |
| What is hidden is not drawn, decided on the card | Unreal, Ubisoft | Only what lies outside the view is left out | H, if measuring shows a need |
| Data that describes itself, for an editor and scripts | Unreal, Unity | No | H |

Not planned: inheritance trees of game objects, and a system of plugins loaded at run time. Both cost more than they bring in an engine of this size.

## Decisions

- **Language:** C++23 everywhere. C only where another library or program must talk to us: SDL3 is a C library, and scripting, if it comes, may get a small
  interface of C functions. Shaders are GLSL, compiled by glslc.
- **Packages:** SDL3 and glslc, and for upscaling AMD's FSR 1 (see below), nothing else in what a game is made of. Dear ImGui (MIT), only in developers' tools (`panel/`), since 30 December. cgltf (MIT) and stb_image (public domain) have the owner's yes
  for step D, in the converter only. Every other package needs their yes when its step comes.
- **Upscaling** (drawing fewer pixels and working out the rest), wanted by the owner on 29 December 2026. Behind an interface of our own, so that methods
  can be exchanged and no game depends on one. In this order:
  1. Now: the scene is drawn at a chosen share of the window's size (50 to 100 %), then made larger by FSR 1. That needs only the finished picture, runs on
     every graphics card, and is two header files under the MIT licence, which are kept in the project with their licence. Text and menus are drawn
     afterwards at full size. A setting "automatic" chooses the share by the time a frame takes.
  2. With smooth edges over time (steps A and E): a method that also uses the frames before, for a calmer picture. It needs depth, the movement of every pixel and a small
     shift of the camera in each frame. Candidate: FSR 2, whose shaders are open source as well. Measure first whether it is worth it.
  3. Not planned: FSR 4 (its present licence forbids changes to parts of it, and SDL_GPU offers no documented way to hand it our Vulkan device) and
     DLSS (NVIDIA cards only).
- **Multiplayer:** not built yet, but kept possible: a fixed simulation step, input as plain actions, and a world whose changes are listed one by one.
- **SDL_GPU stays,** no Vulkan of our own beneath it. It has no ray tracing, mesh shaders or bindless textures, and we do without them.
- **Lamps by clustered forward lighting,** not deferred: glass and water need forward lighting anyway, and it costs less memory traffic, which counts on a
  graphics card built into the processor.
- **Rigid bodies are our own code,** decided by the owner on 29 December 2026 because they want to learn from it. Jolt Physics was the alternative; its
  documentation, and Box2D's and Box3D's articles, are what we compare our methods with. The solver knows nothing of blocks: these are one source of contacts among several.
- **Who writes what:** all code is written for the owner, who reads and studies it and says when they want to write a part (29 December 2026). So each
  pull request explains in plain words what is new and why.
- **Games in repositories of their own,** later. So what a game needs is a library with a clear public face; nothing moves yet.
- **Not now:** virtual geometry, dynamic global illumination, ray tracing, consoles, multiplayer.
