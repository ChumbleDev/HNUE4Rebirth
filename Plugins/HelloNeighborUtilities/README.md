# Hello Neighbor Utilities

A modular Unreal Engine **4.27** plugin for **Hello Neighbor fan projects**. It collects the reusable "plumbing" such projects
keep rebuilding, as drop-in pieces that work with **any** GameInstance, GameMode, Actor or Object, in Blueprint or C++.
You never have to reparent your classes onto plugin classes.

The first feature is a save system modelled on the Hello Neighbor 1 save flow (encrypted slots, rotating autosaves,
per-level object state). It started from the IgorSaves recreation and was rebuilt to be modular. More utilities will be added
over time, each as its own self-contained piece.

> Unofficial fan tool. Not affiliated with or endorsed by tinyBuild or Dynamic Pixels. It contains no code from the commercial game.

---

## Contents
1. [Install](#install)
2. [Features at a glance](#features-at-a-glance)
3. [Save system](#save-system)
   - [Making things saveable](#making-things-saveable)
   - [Saving and loading](#saving-and-loading)
   - [Custom save names](#custom-save-names)
   - [Save tags and Clear Saves](#save-tags-and-clear-saves)
   - [Project settings](#project-settings)
   - [Save file layout](#save-file-layout)
4. [Object Extensions](#object-extensions)
5. [Behavior (AI task system)](#behavior-ai-task-system)
6. [Rotating Component](#rotating-component)
7. [Climbing Box Component](#climbing-box-component)
8. [Dragging Component](#dragging-component)
9. [Hinge Component](#hinge-component)
10. [JSON object (`Json Data`)](#json-object-json-data)
11. [Editor toolbar](#editor-toolbar)
12. [Blueprint reference](#blueprint-reference)
13. [Naming and upgrading from older versions](#naming-and-upgrading-from-older-versions)
14. [Migrating from IgorSaves](#migrating-from-igorsaves)
15. [Project layout & extending](#project-layout--extending)

---

## Install
1. Copy this folder to `<YourProject>/Plugins/HelloNeighborUtilities`.
2. Right-click the `.uproject` > *Generate Visual Studio project files*, then build.
3. Open *Project Settings > Plugins > Hello Neighbor Utilities* and **change the Encryption Key**.

Modules: `HelloNeighborUtilities` (Runtime) and `HelloNeighborUtilitiesEditor` (Editor only: toolbar button, not shipped in games).
Everything appears in Blueprint under the **Hello Neighbor** category.

## Features at a glance
| Feature | What it gives you |
|---|---|
| Subsystem-based save system | Works on whatever GameInstance/GameMode the project uses. No base classes. |
| `Saveable` interface + component | Make any Actor saveable, or register any Object. |
| Per-level object state | Transform, spawn/destroy handling, your own variables via JSON. |
| Rotating autosaves + user saves | `autosave0..N` that cycle on a timer, plus unlimited named user saves. |
| Custom save names | `HNRSave_0`, `HNSaveGame_3`... blank falls back to `sf_0`. |
| Save tags | Several tags per save; projects choose which tags survive **Clear Saves**. |
| Object Extensions | Component-like logic you can add to **any** object, with Post Begin Play and four tick groups. |
| Behavior | The Hello Neighbor style AI task system (priorities, queue, parallel tasks, random weighted Base tasks, move/anim/wait). |
| Climbing Box Component | A Box Component that makes Characters climb: ladders, vines, pipes. Grab, climb up/down, jump off, top exit point. |
| Dragging Component | Makes any actor draggable by any dragger, solid by default (collides, steps, slides) or phasing through everything. |
| Hinge Component | A stateless hinge for doors, lids and gates: snap to an angle, motor to an angle (with an event), or push it and let it swing, with limits, damping, blocking and pawns pushing it open. |
| Rotating Component | Turns any Scene Component: continuous spin or sweep to an angle, easing, loop / ping-pong, spin up/down, pivot. |
| Encrypted files | AES-256 with a per-project key. |
| `Json Data` | Blueprint-friendly JSON object, including a wildcard get/set for any variable type. |
| Editor toolbar | **Clear Saves** / **Clear All Saves** button (bin with a red X, the same icon as the editor's Delete action). |

---

## Save system

### How it is built
| Piece | Role |
|---|---|
| `UHNSaveGameSubsystem` (GameInstance subsystem) | Files, slots, tags, encryption, autosave rotation, `gp.sav`/`os.sav`, deleting. Created automatically. |
| `UHNSaveWorldSubsystem` (World subsystem) | Per-level work: gathers saveables, writes/restores them, applies the active save after a level starts. Created automatically in game worlds. |
| `ISaveable` / `Saveable Component` | How actors opt in. |
| `UHNSaveLibrary` | One-node Blueprint shortcuts that take any world-context object. |
| `UJsonData` | The data container handed to your save/load events. |

Because these are subsystems, **no custom GameInstance or GameMode is required**. Call them from wherever suits you:
a GameMode, a pause-menu widget, a trigger actor, a level blueprint.

### Making things saveable
**Any Actor (interface):** *Class Settings > Interfaces > Add > Saveable*, then implement what you need. All functions are optional.

| Event / function | Purpose |
|---|---|
| `On Save (Json Object)` | Write your variables into the JSON. Transform is stored automatically. |
| `On Load (Json Object)` | Read them back. Transform is restored automatically. |
| `On Pre Save` | Last-moment prep right before writing. |
| `On Post Load` | Like BeginPlay, but after a save was applied. |
| `Get Save Lifecycle` | `Dynamic` (default) or `Persistent`. |
| `Should Skip Save` | Return true to leave this actor out of saves right now. |
| `Should Save Transform` | Components only: also save and restore the (Scene) component's relative transform. Default false. |

**Any Actor (component):** add **Saveable Component** and bind `On Save` / `On Load` / `On Pre Save` / `On Post Load`.
Options: `Save Enabled`, `Save Transform`, `Lifecycle`. Handy when you can't edit an actor's interfaces.

**Components (Actor or Scene Component):** add the **Saveable** interface to the component's own class
(*Class Settings > Interfaces*, or in C++). Every component that implements it is found automatically, on any actor in the level,
whether or not the actor itself is saveable. No registration needed.
* Key: `<actor key>/<component name>`. Default and Components-panel components keep their names between sessions, so this is stable.
  A component added at runtime (Add Component nodes) gets an automatic name that can change; the log warns once per such component.
  Give it a fixed name, or add it in the Components panel.
* Scene components can opt in to saving their **relative transform** by returning true from `Should Save Transform`.
* On load, the owner actor is restored (or respawned, if it is Dynamic) first, then its components get `On Load`.
* Components are always `Persistent`: they are never spawned or destroyed on their own, only their state is restored.
* `Get Saved Object Data`, `Get Loaded Object Data` and `Capture Object Data` accept components too.
* If a component is also registered through `Register Saveable Object`, it is saved once, not twice.

**Non-actor objects:** implement Saveable on the object and call `Register Saveable Object (Object, Key)` on the Save World
Subsystem. The key must be stable between sessions.

**Lifecycle**
* `Dynamic` (default, matches the original behaviour): if the actor is in the save but missing from the level it is **respawned**
  (original name preserved); if it exists but is not in the save it is **destroyed** (it was removed before the save was made,
  e.g. a collected pickup).
* `Persistent`: never spawned or destroyed; only state is restored. Use for the player, the neighbor, managers.

### Saving and loading
Common one-node calls (any Blueprint with a world context):

| Node | Does |
|---|---|
| `Save Game` | User save. Slot -1 = next free. |
| `Save Game With Params` | User save with a custom name and tags (see below). |
| `Autosave` | Writes the current rotating autosave slot. |
| `Load Save (Save Name)` | Makes that save active, opens its level; objects are restored when the level starts. |
| `Load Active Save` | Reloads the active save (last loaded or written this session). False if there is none. |
| `Continue Latest Save` | Same as Load Save, for the newest save. |
| `Get Latest Save` | Returns the newest save's info (`Found`, file name, level, date, tags) without loading it. |
| `Get Save by Name` | Info for one save ("sf_4", "HNRSave_0"); `Found` is false if it does not exist. |
| `Get All Saves` / `Get Saves with Tag` / `Get Latest Save with Tag` | Query the slot list. |
| `Has Any Saves` / `Delete Save` / `Rename Save` | Housekeeping. |
| `Start New Game` | Forgets the active save so the first level isn't overwritten by an old one. |
| `Clear Saves (Include Protected)` | Delete saves at runtime (same rules as the toolbar). |

The **Save Game Subsystem** also has: `Get Saves by Level`, `Get Saves with Any Tag` / `All Tags`, `Get Latest User Save` / `Latest Autosave` / `Oldest Save`,
`Continue Latest Save with Tag`, `Set Save Tags` / `Add Save Tag` / `Remove Save Tag` (edit tags of an existing save), `Rename Save` (user saves only).

For the full API use **Get Game Instance Subsystem** (class `Save Game Subsystem`) (slot list, info, delete, tags, `On Save Game` event) and
**Get Save World Subsystem** (`Set Saving Enabled`, `Is Level Loaded`, `On Level Loaded`, `Load Level Objects`, registration).

**Getting the Json Data outside On Save / On Load.** The `Json Data` an object was saved with is not only available inside the
events:

| Node | Returns |
|---|---|
| `Get Saved Object Data (Object, Save Name)` | What a save file holds for that object (Save Name blank = active/newest save). `Found` is false if it is not in the save. |
| `Get Loaded Object Data (Object)` | The `Json Data` the object received in its last `On Load`. |
| `Capture Object Data (Object)` | What the object would be saved with right now (runs `On Pre Save` / `On Save`, writes no file). |
| `Get Save Data (Save Name)` | The whole save as `Json Data` (Version, StartMap, Tags, DateTime, Maps...). |

The first three also exist on the **HN Save World Subsystem** (`Get Saved Object Data by Key` reads objects that do not exist right now, with a level
and save name); `Get Save Data` is on the **HN Save Game Subsystem**. The object must be saveable (Saveable interface/component, or registered).

**Debugging a load:** every load logs a line like `LoadLevelObjects: save 'sf_0', level '/Game/Maps/X': 12 object(s) in save, 12 restored ...` under `LogHNUtilities`, and warns when the level is missing from the save, nothing in the level implements `Saveable`, or a saved object has no match in the level. Check the Output Log first if `On Load` does not fire.

**Loops are prevented:** loading a save that belongs to the level you are already in restores it in place instead of reopening the level, so calling `Continue Latest Save` / `Load Save` from that level's GameMode BeginPlay is safe. Loading a save for a *different* level opens that level as usual.

**Timing:** don't call the save nodes from a GameInstance Blueprint's *Event Init*. In UE 4.27 that event runs before the engine creates subsystems, so the plugin isn't there yet (the log says so). Use GameMode/Level BeginPlay, a widget, or anything later.

If a load returns false, the reason is logged (`LogHNUtilities`, warning) and shown as red on-screen text in non-shipping builds: unknown name, key mismatch, missing file, or no world. Names may be given as `sf_0`, `sf_0.sav` or in any case.

**When is a save applied?** One tick after a level begins play, *if a save is active*. A save becomes active when you call
`Load Save` / `Continue Latest Save`, and after any save is written during the session. Enable
*Auto Load Latest Save On Level Start* for the original always-load behaviour. Call `Start New Game` for a fresh game.

Saves carry over other levels' data: saving in level B keeps what was saved for level A in the same file.

### Custom save names
`FSaveGameParams.SaveName` is a **file-name prefix**:

| Save Name | Files created |
|---|---|
| *(blank)* | `sf_0`, `sf_1`, `sf_2`... (default) |
| `HNRSave` | `HNRSave_0`, `HNRSave_1`... |
| `HNSaveGame` | `HNSaveGame_0`... |

* Numbers count up per prefix (or set `Selected Slot` to overwrite a specific one).
* Invalid file characters are replaced; names starting with `autosave`, or equal to `gp`/`os`, are prefixed with `sf_` so they can't collide with system files.
* Autosaves ignore the name and always use `autosaveN`.
* `Make User Save File Name (Prefix, Slot)` previews the result.

### Save tags and Clear Saves
Every save can carry **any number of tags** (`FSaveGameParams.Tags`, an array of Names), e.g. `Story`, `Checkpoint`, `Manual`, `DoNotDelete`.
Autosaves automatically get the tag `Autosave`.

Projects configure, in *Project Settings > Plugins > Hello Neighbor Utilities > Save System|Tags*, a list of **Protected Save Tags**:

* **Clear Saves**: deletes every save *except* those with **at least one** protected tag.
* **Clear All Saves**: ignores tags and deletes everything.

Example: protect `Story` and `Checkpoint`; a developer's "Clear Saves" wipes test/manual/autosaves but keeps the story saves they
want to ship or revisit. Saves that can't be decrypted (wrong key) have unknown tags, so *Clear Saves* skips them and
*Clear All Saves* removes them. `gp.sav` and `os.sav` (settings files) are never deleted by either.

Query helpers: `Get Saves With Tag`, `Is Save Protected`, and each `Save Slot Data` exposes its `Tags`.

### Project settings
*Project Settings > Plugins > Hello Neighbor Utilities*

| Setting | Meaning |
|---|---|
| Encryption Key | AES-256 key (first 32 bytes used; shorter keys are padded). **Change it.** |
| Save Version | Written into every save so you can detect old builds. |
| Autosave Slot Rotation Seconds | Every n seconds the autosave moves to the next slot. |
| Autosave Slot Count | Number of rotating autosave files. |
| Max User Saves | Value returned by `Get Max Saves`. |
| Auto Load Latest Save On Level Start | Original behaviour: always restore the newest save. |
| Protected Save Tags | Tags *Clear Saves* keeps. |
| Verbose Logging | Log save/load activity to `LogHNUtilities`. |

### Save file layout
Files live in `<Project>/Saved/SaveGames/`: `autosaveN.sav`, user saves (`sf_N.sav` or `<Prefix>_N.sav`), plus `gp.sav`
(free-form project data, `Get Game Params`) and `os.sav` (bookkeeping). Decrypted, a save looks like:

```json
{
  "Version": 1,
  "StartMap": "/Game/Maps/Basement",
  "Tags": ["Story"],
  "DateTime": { "Date": "03.12.2026", "Time": "14:05:31" },
  "Maps": {
    "/Game/Maps/Basement": {
      "Objects": {
        "/Game/Maps/Basement.Basement:PersistentLevel.BP_Door_C_3": {
          "Lifecycle": 0, "Class": "/Game/BP/BP_Door.BP_Door_C", "Name": "BP_Door_C_3",
          "Transform": { "...": "..." }
        }
      }
    }
  }
}
```
Keys have the PIE prefix (`UEDPIE_0_`) stripped, so saves made in the editor load in packaged builds.
`Decrypt Save As String` (development only) shows this for debugging.

---

## Object Extensions

An **Object Extension** is a small reusable piece of logic that you attach to *any* object, like an Actor Component, but
it is not limited to actors: it works on actors, components, the GameInstance, widgets, or any plain `UObject`.
(Other names for the same idea: Blueprint Extensions, BP Extensions, Base Extensions.)

**Make one:** Content Browser > Blueprint Class > pick **Object Extension** as the parent. Open it and use the events:

| Event | When |
|---|---|
| `Event Begin Play` | The owner is ready (for actors: it has begun play) and the extension starts. |
| `Event Post Begin Play` | One frame later. Everything created in Begin Play exists now, so bind widget/component events here. |
| `Event End Play (Reason)` | The owner ended play, was destroyed, the world is closing, or the extension was removed. |
| `Event Tick Pre Physics` | Before physics starts (normal gameplay logic). |
| `Event Tick During Physics` | While physics simulates. |
| `Event Tick Post Physics` | After physics (read simulated results). |
| `Event Tick Post Update Work` | After animation/movement updates (cameras, things that follow other things). |
| `Event Activated` / `Event Deactivated` | `Activate` / `Deactivate` were called (or Auto Activate ran). |

Ticking is **off by default**: tick the groups you need in the extension's **Class Defaults** (`Tick Pre Physics`, ...,
`Tick Interval`, `Tick When Paused`) or switch them at runtime with `Set Tick Group Enabled`. Inactive extensions do not tick.

**Add one:** the `Add Object Extension by Class` node (works on any object; `Unique` returns the existing one instead of a
second copy; `Tags` adds extension tags), or put an **Extension Host** component on an actor and list the extensions in
its details (class list, or *Instanced Extensions* to tweak values per actor).

**Find them:**

| Node | Returns |
|---|---|
| `Get Extension by Class` / `Get Extensions by Class` | First / all extensions of that class (child classes match). The output pin takes the class you pick. |
| `Get Extension by Tag` / `Get Extensions by Tag` | By extension tag (`Extension Tags` on the extension, or the `Tags` pin when adding). |
| `Get Extension by Interface` / `Get Extensions by Interface` | Extensions whose class implements an interface. |
| `Has Extension of Class` / `with Tag` / `with Interface` | Booleans. |
| `Get All Extensions`, `Get Extension Count` | Everything on the owner. |
| `Remove Object Extension`, `... by Class`, `... by Tag` | Ends and removes extensions (End Play runs). |

Inside an extension: `Get Extension Owner`, `Get Extension Owner Actor`, `Add/Remove/Has Extension Tag`, `Remove Extension`.
`Get World` works, so Delay, Get Player Controller and similar world-context nodes can be used inside extensions.

Notes: extensions only run in game worlds (not in the editor preview). Actors end their extensions automatically; for other
owners End Play runs when the world is torn down or within about a second after the owner is destroyed.

---

## Behavior (AI task system)

A recreation of the task system Hello Neighbor's AI is built on, ported from
[ShatalovBehavior](https://gitlab.com/thelightxen/ShatalovBehavior) by XenFFly (MIT, see
`Source/HelloNeighborUtilities/Private/Behavior/LICENSE-ShatalovBehavior.txt`), which recreates the system by Anton Shatalov.
It is built on Unreal's `UGameplayTask`. Unlike the original, you do not need a special owner Actor: add a
**Behavior Component** to any Actor (for movement tasks, a Character/Pawn with an AI Controller).

**Quick start**
1. Add a **Behavior Component** to your AI Character. Leave *Auto Start* on.
2. Make Blueprint classes with parent **Behavior** (right-click > Blueprint Class > All Classes > *Behavior*), one per thing the AI can do.
3. Make one more Behavior, set its **Type** to **Base**, and fill its **Behaviors** list with your tasks (weight, cooldown, max per stage, random repeats).
4. Set the component's **Start Behavior** to that Base behavior. The AI now picks tasks from the list on its own.

**The chain.** The component owns the *root* behavior. Tasks run as a chain below it:
`Root -> Base (random picker) -> Task -> sub-task ...`. Parallel tasks run beside the chain.

| Type | Meaning |
|---|---|
| **Default** | A normal task. It runs as the child of the task that started it. |
| **Parallel** | Runs separately from the chain (e.g. a task that watches for noise while the AI walks). |
| **Base** | Holds a list of Default tasks and picks one at random (by weight) whenever nothing is running below it. |

**Priority.** Lower number = higher priority (default 127). A new task with an equal or higher priority than the running one
replaces it (the old one finishes as *Skipped*, code `OverrideTask`). A lower-priority task waits in the queue until the
running one ends. *Only One Instance* stops a second copy of the same class from running.

**Events** (override them in your Behavior): `Event Beh Start`, `Event Beh Tick`, `On Behavior Finished (Result, Failed Code)`,
`On Child Behavior Finished`, `On Move Completed`, `On Interrupt`.

**Results.** `Finish Behavior (Success | Failed | Skipped, Failed Code)`. The parent receives them in `On Child Behavior Finished`,
so a parent can react to e.g. `Failed` with code `CantMove`.

| Node | What it does |
|---|---|
| `Run Behavior (Class, Ready)` | Starts a child (or queues it). *Ready = false* lets you set values first, then call `Ready`. |
| `Run Delayed Behavior (Class, Time)` | Starts it after the delay, once nothing else is running or queued. |
| `Finish Behavior` | Ends this task and its children. |
| `Set Interrupted` / `Is Interrupted` | Asks the task to wrap up fast (`On Interrupt`). |
| `Set Is Locked` / `Is Locked` | A locked task (and its parents) cannot finish until unlocked. |
| `Is Behavior Valid` | **Check this first in any delegate/timer/tick** that can fire after the task finished. |
| `Get Parent / Child Behavior`, `Get Behavior Owner`, `Get Behavior Base`, `Get Last Behavior`, `Get Behavior In Queue`, `Get Parallel Behaviors`, `Get Debug Hierarchy` | Navigate the chain. |
| `Get AI Controller`, `Set Used Actor` / `Get Used Actor` | Helpers for the Pawn and for a thing the task works on. |
| `Run Beh Move (Location, Acceptance Radius)` | Walks the Pawn there with pathfinding; result arrives in `On Move Completed`. |
| `Run Beh Anim (Animation, Looping, Reset Pose)` | Plays an animation on the Character mesh. |
| Behavior Component: `Start Behaviors`, `Stop Behaviors`, `Run Behavior`, `Get Root Behavior`, `Is Behavior Running` | Control from the Actor's side. |

Built-in tasks (also usable as parent classes or via `Run Behavior`): **Beh Move**, **Beh Anim**, **Beh Wait** (`Wait Time`).

**Rules of thumb.** Unbind any delegate you bound in `Event Beh Start` inside `On Behavior Finished`. Use `Is Behavior Valid`
before touching things from timers. In C++ use the `BehDelay` helper instead of raw timers.

If you also have the original ShatalovBehavior plugin installed, remove it: the class names are the same.

---

## Rotating Component
A general-purpose rotator, written from scratch for this plugin (no Hello Neighbor code or assets are used). It covers what the Mod Kit's Rotation Component exposes (state, angle, speed, loop, alpha, tick interval, state-change event) and goes further.
Add **Rotating Component** to any Actor and drag it under the component you want to turn (a mesh, a light, a camera, a whole
group): it rotates whatever it is attached to. To turn a different component, attach the Rotating Component to it.
The target's Mobility must be **Movable**.

| Setting | What it does |
|---|---|
| Mode: Continuous | Spins forever at `Rotation Rate` (degrees per second per axis, negative = other way). |
| Mode: To Angle | Turns by `Target Angle` over `Duration`, with `Easing`, then `Loop Mode`: **Once**, **Loop** or **Ping-Pong**. |
| Speed Multiplier | Scales either mode; negative runs backwards. Changes ease in over `Spin Up Time` / `Spin Down Time`. |
| Start Delay, Start Rotating | Wait before turning; turn at Begin Play or wait for `Start Rotation`. |
| Local Space, Pivot Offset | Local or world axes; turn around a point other than the origin (in the target's local space). |
| Tick Interval, Tick When Paused | Cheaper updates for background props; keep turning in pause menus. |

Nodes (**Hello Neighbor > Rotation**): `Start Rotation`, `Stop Rotation` (with spin down), `Set Rotating`, `Reset Rotation`
(restores the Begin Play transform), `Set Sweep Progress` (scrub a To Angle sweep from 0 to 1, e.g. a lever), `Play Forward` / `Play Reverse` / `Toggle Direction` (a door or gate that opens and closes, turning around smoothly mid-swing), `Rotate By` (one-off sweep, e.g. open a door 90 degrees in 1.5 s), `Spin At`, `Set Speed Multiplier`,
`Is Rotating`, `Get Current Speed`, `Get Sweep Progress`, `Get Cycle Count`.
Events: `On Rotation Started`, `On Rotation Stopped`, `On Rotation Finished` (a Once sweep reached its end), `On Cycle Completed`.

---

## Climbing Box Component
A box that makes Characters climbable: ladders, vines, pipes, ropes, scaffolding. Written from scratch (the Hello Neighbor ladder was studied for how it behaves, none of its code or assets are used) and not tied to any actor class.
Add **Climbing Box Component** to any Actor and size the box around the climbable part. The box's red X arrow points out of the **front**, the side a character climbs from; the blue Z axis is the climbing direction (a tilted box is a sloped climb).

A Character that walks into the box facing it grabs on, is pulled onto the centre line, and climbs while forward / back movement input is held (relative to where the player looks). It lets go at the top and bottom, by jumping, or when released from Blueprint. While climbing the character is in a custom movement mode the engine leaves alone, and returns to Falling when it lets go.

| Setting | What it does |
|---|---|
| Auto Grab, Two Sided, Grab Facing Threshold | Grab on walking into the box; also climbable from the back; how directly the character must face it. |
| Required Actor Tag, Regrab Cooldown | Limit who can climb; pause before the same character can grab again. |
| Climb Speed, Hold Distance, Snap Speed | cm/s; how far in front of the centre line the character hangs; how fast it is pulled onto that line. |
| Face Box, Turn Speed | Turn the character towards the box (skipped when the character already follows the camera yaw). |
| Use Movement Input | Off = drive it yourself with `Set Climb Input`. |
| Allow Jump Off, Jump Off Speed, Jump Off Up Speed | Jump button lets go and throws the character off the front. |
| Top Exit Percent, Bottom Exit Percent | How far along the box counts as an end. Reaching the floor also lets go. |
| Move To Top Exit, Top Exit Offset | At the top, place the character's feet at this point (box local space, relative to the centre of the top face). |

Nodes (**Hello Neighbor > Climbing**): `Grab Climb`, `Release Climb` (optionally launching), `Release All`, `Set Climb Input`, `Is Climbing`, `Has Climbers`, `Get Climbers`, `Get Climb Progress`, `Get Climb Velocity`.
Events: `On Climb Started (Character)`, `On Climb Ended (Character, Reason: Top / Bottom / Jump / Left Box / Released / Interrupted)`. Use them for animations, sounds or hands-on-ladder IK.
It is meant for single player or the server; there is no client prediction.

---

## Dragging Component
Add **Dragging Component** to an Actor to make it draggable: furniture, crates, carts. Call `Start Drag` with the dragger (usually the player's Character, from an interact or input event) and the actor follows it, keeping the offset it had when grabbed, until `Stop Drag`.
Inspired by the Hello Neighbor pre-alpha's right hand, but it works with any actor and any dragger, and nothing from the game is used.

| Setting | What it does |
|---|---|
| Can Be Dragged | Turn off to make it undraggable (lets go if dragged). |
| **Phase Through Others** | Off (default): the actor is solid, it sweeps through the world, steps over low edges, slides along walls and never goes through anything. On: it follows the dragger exactly, through everything. |
| Pull Dragger Back | When the actor is blocked, the dragger is pulled back too, so it cannot walk away from it. |
| Follow Dragger Jumps | Off (default): when the dragger jumps or falls the actor keeps its height (it still follows on the ground, slopes and stairs included). On: it goes up and down with the dragger. Only matters with Apply Gravity off. |
| Use Bounds For Collision | On (default): collision is tested with a box around each solid part, which works for any mesh. Off: the mesh's own simple collision is swept, which only works if it has simple collision (complex-only meshes would pass through everything). |
| Debug Dragging | Shows on screen what is blocking the actor (name, normal, time) and draws a red line along the surface that blocks it. |
| Apply Gravity, Max Step Height | The actor falls to the floor and stays on it; edges up to this high are stepped over (default 3 cm, like the original). |
| Dragger Walk Speed | A Character dragger's Max Walk Speed while dragging (restored on release). 0 = leave it. |
| Max Drag Distance | Let go if it gets further away than this. 0 = never. |
| Ignore Dragger Collision | The dragger and the actor do not block each other, so you can push as well as pull. |

Nodes (**Hello Neighbor > Dragging**): `Start Drag`, `Stop Drag`, `Is Being Dragged`, `Get Dragger`, `Get Dragging Component` (of an actor). Events: `On Drag Started`, `On Drag Ended`.
Every solid part of the actor (not just its root) is swept, so a mesh under a plain scene root still collides. `Start Drag` returns false if the dragger is standing on the actor or in the air.
A physics-simulating actor stops simulating while dragged and resumes when let go. The actor's root should be a primitive component set to Movable.

---

## Hinge Component
A hinge for doors, lids, gates, hatches, cabinet doors and levers. It has **no open / closed states**: it just has an angle, and you decide how it gets there. Written from scratch (the Hello Neighbor ModKit door was only studied for how it behaves; none of its code or assets are used).

**Setup:** attach the **Hinge Component** to the thing that swings (the door mesh) and place the component **on the hinge**: its location is the pivot, and **Hinge Axis** (in the component's own space, default Z = up) is the axis. The attach parent swings around it. Angle 0 is the pose the door was placed in.

Three ways to move it, mix them freely:
| Way | Use it for |
|---|---|
| `Set Angle` | Snap to an angle. Call it every frame from your own mover component and the hinge just follows. |
| `Move To Angle` (`Toggle Between Angles`) | A motor drives there (speed, acceleration, ease-out) and fires **On Angle Reached**. |
| `Push` / `Push Away From (Actor)` | Gives it speed; it then swings freely with damping and friction, bounces off its limits and settles. |

| Setting | What it does |
|---|---|
| Hinge Axis, Start Angle | The axis in the component's space, and the angle it starts at. |
| Limit Angle, Min / Max Angle, Limit Bounce | Default -90 to 90 so it can swing either way. Limit Bounce is the speed kept when a free swing hits a limit. |
| Angular Damping, Friction | How quickly a free swing slows down and stops. |
| Motor Speed / Acceleration / Gain, Tolerance, Hold Target | Motor strength, how it eases into the target, how close counts as arrived, and whether it keeps holding the target afterwards (a latched door that pushes back). |
| Blocked By Collision | The swing stops when it would move into something solid that was not already touching it (a chair, a character), and fires **On Blocked**. The attach parent must be a primitive with collision. |
| Pushed By Characters, Push Strength | Pawns walking into the door push it, by their speed at the point where they touch it. The door must block them. |

Events: `On Angle Changed`, `On Angle Reached` (motor arrived), `On Settled` (at rest), `On Limit Reached` (with impact speed), `On Blocked`.
Queries: `Get Angle`, `Get Angular Speed`, `Get Angle Alpha`, `Is Motor Active`, `Get Motor Target`, `Is Moving`, `Get Hinge Target`.
Nothing ticks while it is at rest. `Stop Motor` gives up a motor that is pushing against an obstruction. A door that opens away from whoever pushes it: `Push Away From Actor` with the player.

---

## JSON object (`Json Data`)
`UJsonData` is the object passed to your `On Save` / `On Load` events. Nodes live under **Hello Neighbor > JSON**:
get/set for Bool, String, Float, Integer(64), Vector, Rotator, Transform, nested objects, and arrays of these, plus
`Set/Get Value as Wildcard` which stores **any** single variable (structs, enums, soft references...) without per-type nodes.
For containers there are three more universal pairs, each taking any element type:
**`Set/Get Array as Wildcard`**, **`Set/Get Set as Wildcard`** and **`Set/Get Map as Wildcard`**. Wire in your variable and the pin takes its type.
`Get ... as Wildcard` returns false (and leaves the variable alone) when the field is missing or was stored as something else.
Arrays and sets are written as JSON arrays and maps as JSON objects, so a Set restores in whatever order the engine chooses.
Keep map keys to simple types (string, name, number, enum): they become JSON object keys.
Nested objects returned by the getters are owned by their parent, so you don't need to keep references alive.
The nested-object nodes are named **Get Value as Json Data** / **Get Value as Json Data Array** (they were "Get Value as Object(s)"; existing Blueprints keep working, only the name changed).

**References** (Hello Neighbor > JSON > Reference), each with an array version:
`Set/Get Value as Object` saves any object by path plus its class, and gets back what was saved, as it really is.
`Get Value as Object with Class` has an extra **As Class** input and casts like a Blueprint cast: a wrong class gives null and false (the array version nulls the wrong elements and returns false).
`Set/Get Value as Class`, `Set/Get Value as Soft Object` and `Set/Get Value as Soft Class` store plain paths, so there is no "with Class" version of them.
Objects come back only if they still exist (level actors, loaded or loadable assets); a missing one gives null and false.

## Editor toolbar
The level editor toolbar gets a **Clear Saves** button (bin with a red X, the same icon as the editor's Delete action) with a drop-down:

* **Clear Saves**: deletes saves except those with a protected tag.
* **Clear All Saves**: deletes everything, ignoring tags.

Both ask for confirmation and report how many files were deleted/kept. They work on `Saved/SaveGames` directly, so no PIE session is needed.
The editor module is not part of packaged builds.

## Blueprint reference
All categories are under **Hello Neighbor** (`Hello Neighbor|Save`, `Hello Neighbor|JSON`). Everything is under the **Hello Neighbor** category in the node palette.

## Naming and upgrading from older versions

Functions, structs, enums and normal classes no longer carry an `HN` prefix. The prefix stays only on the plugin's
subsystems, function libraries and settings (`HN Save Game Subsystem`, `HN Save World Subsystem`, `HN Save Library`,
`HN Object Extension Library`, Project Settings). Nodes to get the subsystems were removed: use Unreal's own
**Get Game Instance Subsystem** / **Get World Subsystem** nodes, or the library shortcuts that take a world context.

If you already used an earlier version in Blueprints, add the redirects from [`Docs/CoreRedirects.ini`](Docs/CoreRedirects.ini)
to your project's `Config/DefaultEngine.ini` so existing nodes, variables and interface functions are renamed automatically,
then open and re-save the affected assets.

| Old | New |
|---|---|
| `HN JSON` (`UHNJson`) | `Json Data` (`UJsonData`) |
| `HN Saveable` interface / `HN Saveable Component` | `Saveable` / `Saveable Component` |
| `HN On Save / On Load / On Pre Save / On Post Load` | `On Save / On Load / On Pre Save / On Post Load` |
| `HN Get Lifecycle` / `HN Skip Save` | `Get Save Lifecycle` / `Should Skip Save` |
| `HN Slot Data`, `HN Save Params`, `HN Save Type`, `HN Save Lifecycle` | `Save Slot Data`, `Save Game Params`, `Save Type`, `Save Lifecycle` |
| `HN Object Extension`, `HN Extensions` component | `Object Extension`, `Extension Host` |
| `HN Save Game`, `HN Load Save`, ... | `Save Game`, `Load Save`, ... |

---

## Migrating from IgorSaves
| IgorSaves | Here |
|---|---|
| `UHelloNeighborRebornGameInstance` | `UHNSaveGameSubsystem` (no subclassing) |
| `AHelloNeighborRebornGameMode` + `URecoveryData` | `UHNSaveWorldSubsystem` |
| `AFlatActor` | `ISaveable` / `Saveable Component` |
| `UJSONLibrary` | `UJsonData` |
| `EncryptionJsonKey`, `TimeAutosave` | Project Settings |
| `m_oSlotData`, `LoadSlotFile` | active slot, `Load Save` |

Behaviour differences: saves are only auto-applied when active (see above); fixes for a duplicate-variable compile error, the
`"TIme"` key typo (old saves still read), and crashes on missing/empty files. The original source is kept in `_Legacy/`
(outside `Source/`, not compiled).

## Project layout & extending
```
HelloNeighborUtilities.uplugin
Resources/                     icons
Source/HelloNeighborUtilities/        Runtime module
  Public|Private/Core            settings, log category
  Public|Private/Json            UJsonData
  Public|Private/Behavior        AI task system (from ShatalovBehavior, MIT)
  Public|Private/Save            save system
  Public|Private/Extensions      Object Extensions
Source/HelloNeighborUtilitiesEditor/  Editor module (toolbar)
```
New utilities get their own folder under `Core`-style siblings (e.g. `Source/HelloNeighborUtilities/Public/<Feature>/`)
and their own subsystem/interface, so features stay independent of each other.
