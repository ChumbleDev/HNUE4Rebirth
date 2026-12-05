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
5. [JSON object (`HN JSON`)](#json-object-hn-json)
6. [Editor toolbar](#editor-toolbar)
7. [Blueprint reference](#blueprint-reference)
8. [Migrating from IgorSaves](#migrating-from-igorsaves)
9. [Project layout & extending](#project-layout--extending)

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
| `HN Saveable` interface + component | Make any Actor saveable, or register any Object. |
| Per-level object state | Transform, spawn/destroy handling, your own variables via JSON. |
| Rotating autosaves + user saves | `autosave0..N` that cycle on a timer, plus unlimited named user saves. |
| Custom save names | `HNRSave_0`, `HNSaveGame_3`... blank falls back to `sf_0`. |
| Save tags | Several tags per save; projects choose which tags survive **Clear Saves**. |
| Object Extensions | Component-like logic you can add to **any** object, with Post Begin Play and four tick groups. |
| Encrypted files | AES-256 with a per-project key. |
| `HN JSON` | Blueprint-friendly JSON object, including a wildcard get/set for any variable type. |
| Editor toolbar | **Clear Saves** / **Clear All Saves** button (bin with a red X, the same icon as the editor's Delete action). |

---

## Save system

### How it is built
| Piece | Role |
|---|---|
| `UHNSaveGameSubsystem` (GameInstance subsystem) | Files, slots, tags, encryption, autosave rotation, `gp.sav`/`os.sav`, deleting. Created automatically. |
| `UHNSaveWorldSubsystem` (World subsystem) | Per-level work: gathers saveables, writes/restores them, applies the active save after a level starts. Created automatically in game worlds. |
| `IHNSaveable` / `HN Saveable Component` | How actors opt in. |
| `UHNSaveLibrary` | One-node Blueprint shortcuts that take any world-context object. |
| `UHNJson` | The data container handed to your save/load events. |

Because these are subsystems, **no custom GameInstance or GameMode is required**. Call them from wherever suits you:
a GameMode, a pause-menu widget, a trigger actor, a level blueprint.

### Making things saveable
**Any Actor (interface):** *Class Settings > Interfaces > Add > HN Saveable*, then implement what you need. All functions are optional.

| Event / function | Purpose |
|---|---|
| `HN On Save (Json Object)` | Write your variables into the JSON. Transform is stored automatically. |
| `HN On Load (Json Object)` | Read them back. Transform is restored automatically. |
| `HN On Pre Save` | Last-moment prep right before writing. |
| `HN On Post Load` | Like BeginPlay, but after a save was applied. |
| `HN Get Lifecycle` | `Dynamic` (default) or `Persistent`. |
| `HN Skip Save` | Return true to leave this actor out of saves right now. |

**Any Actor (component):** add **HN Saveable Component** and bind `On Save` / `On Load` / `On Pre Save` / `On Post Load`.
Options: `Save Enabled`, `Save Transform`, `Lifecycle`. Handy when you can't edit an actor's interfaces.

**Non-actor objects:** implement HN Saveable on the object and call `Register Saveable Object (Object, Key)` on the HN Save World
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
| `HN Save Game` | User save. Slot -1 = next free. |
| `HN Save Game With Params` | User save with a custom name and tags (see below). |
| `HN Autosave` | Writes the current rotating autosave slot. |
| `HN Load Save (Save Name)` | Makes that save active, opens its level; objects are restored when the level starts. |
| `HN Load Active Save` | Reloads the active save (last loaded or written this session). False if there is none. |
| `HN Continue Latest Save` | Same as Load Save, for the newest save. |
| `HN Get Latest Save` | Returns the newest save's info (`Found`, file name, level, date, tags) without loading it. |
| `HN Get Save by Name` | Info for one save ("sf_4", "HNRSave_0"); `Found` is false if it does not exist. |
| `HN Get All Saves` / `HN Get Saves with Tag` / `HN Get Latest Save with Tag` | Query the slot list. |
| `HN Has Any Saves` / `HN Delete Save` / `HN Rename Save` | Housekeeping. |
| `HN Start New Game` | Forgets the active save so the first level isn't overwritten by an old one. |
| `HN Clear Saves (Include Protected)` | Delete saves at runtime (same rules as the toolbar). |

The **HN Save Game Subsystem** also has: `Get Saves by Level`, `Get Saves with Any Tag` / `All Tags`, `Get Latest User Save` / `Latest Autosave` / `Oldest Save`,
`Continue Latest Save with Tag`, `Set Save Tags` / `Add Save Tag` / `Remove Save Tag` (edit tags of an existing save), `Rename Save` (user saves only).

For the full API use **Get HN Save Game Subsystem** (slot list, info, delete, tags, `On Save Game` event) and
**Get HN Save World Subsystem** (`Set Saving Enabled`, `Is Level Loaded`, `On Level Loaded`, `Load Level Objects`, registration).

**Debugging a load:** every load logs a line like `LoadLevelObjects: save 'sf_0', level '/Game/Maps/X': 12 object(s) in save, 12 restored ...` under `LogHNUtilities`, and warns when the level is missing from the save, nothing in the level implements `HN Saveable`, or a saved object has no match in the level. Check the Output Log first if `HN On Load` does not fire.

**Loops are prevented:** loading a save that belongs to the level you are already in restores it in place instead of reopening the level, so calling `HN Continue Latest Save` / `HN Load Save` from that level's GameMode BeginPlay is safe. Loading a save for a *different* level opens that level as usual.

**Timing:** don't call the save nodes from a GameInstance Blueprint's *Event Init*. In UE 4.27 that event runs before the engine creates subsystems, so the plugin isn't there yet (the log says so). Use GameMode/Level BeginPlay, a widget, or anything later.

If a load returns false, the reason is logged (`LogHNUtilities`, warning) and shown as red on-screen text in non-shipping builds: unknown name, key mismatch, missing file, or no world. Names may be given as `sf_0`, `sf_0.sav` or in any case.

**When is a save applied?** One tick after a level begins play, *if a save is active*. A save becomes active when you call
`HN Load Save` / `HN Continue Latest Save`, and after any save is written during the session. Enable
*Auto Load Latest Save On Level Start* for the original always-load behaviour. Call `HN Start New Game` for a fresh game.

Saves carry over other levels' data: saving in level B keeps what was saved for level A in the same file.

### Custom save names
`FHNSaveParams.SaveName` is a **file-name prefix**:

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
Every save can carry **any number of tags** (`FHNSaveParams.Tags`, an array of Names), e.g. `Story`, `Checkpoint`, `Manual`, `DoNotDelete`.
Autosaves automatically get the tag `Autosave`.

Projects configure, in *Project Settings > Plugins > Hello Neighbor Utilities > Save System|Tags*, a list of **Protected Save Tags**:

* **Clear Saves**: deletes every save *except* those with **at least one** protected tag.
* **Clear All Saves**: ignores tags and deletes everything.

Example: protect `Story` and `Checkpoint`; a developer's "Clear Saves" wipes test/manual/autosaves but keeps the story saves they
want to ship or revisit. Saves that can't be decrypted (wrong key) have unknown tags, so *Clear Saves* skips them and
*Clear All Saves* removes them. `gp.sav` and `os.sav` (settings files) are never deleted by either.

Query helpers: `Get Saves With Tag`, `Is Save Protected`, and each `HN Slot Data` exposes its `Tags`.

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

**Make one:** Content Browser > Blueprint Class > pick **HN Object Extension** as the parent. Open it and use the events:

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
second copy; `Tags` adds extension tags), or put an **HN Extensions** component on an actor and list the extensions in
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

## JSON object (`HN JSON`)
`UHNJson` is the object passed to your `On Save` / `On Load` events. Nodes live under **Hello Neighbor > JSON**:
get/set for Bool, String, Float, Integer(64), Vector, Rotator, Transform, nested objects, and arrays of these, plus
`Set/Get Value as Wildcard` which stores **any** variable type (structs, arrays, enums, soft references) without per-type nodes.
Nested objects returned by the getters are owned by their parent, so you don't need to keep references alive.

## Editor toolbar
The level editor toolbar gets a **Clear Saves** button (bin with a red X, the same icon as the editor's Delete action) with a drop-down:

* **Clear Saves**: deletes saves except those with a protected tag.
* **Clear All Saves**: deletes everything, ignoring tags.

Both ask for confirmation and report how many files were deleted/kept. They work on `Saved/SaveGames` directly, so no PIE session is needed.
The editor module is not part of packaged builds.

## Blueprint reference
All categories are under **Hello Neighbor** (`Hello Neighbor|Save`, `Hello Neighbor|JSON`). Search for `HN` in the node palette.

## Migrating from IgorSaves
| IgorSaves | Here |
|---|---|
| `UHelloNeighborRebornGameInstance` | `UHNSaveGameSubsystem` (no subclassing) |
| `AHelloNeighborRebornGameMode` + `URecoveryData` | `UHNSaveWorldSubsystem` |
| `AFlatActor` | `IHNSaveable` / `HN Saveable Component` |
| `UJSONLibrary` | `UHNJson` |
| `EncryptionJsonKey`, `TimeAutosave` | Project Settings |
| `m_oSlotData`, `LoadSlotFile` | active slot, `HN Load Save` |

Behaviour differences: saves are only auto-applied when active (see above); fixes for a duplicate-variable compile error, the
`"TIme"` key typo (old saves still read), and crashes on missing/empty files. The original source is kept in `_Legacy/`
(outside `Source/`, not compiled).

## Project layout & extending
```
HelloNeighborUtilities.uplugin
Resources/                     icons
Source/HelloNeighborUtilities/        Runtime module
  Public|Private/Core            settings, log category
  Public|Private/Json            UHNJson
  Public|Private/Save            save system
  Public|Private/Extensions      Object Extensions
Source/HelloNeighborUtilitiesEditor/  Editor module (toolbar)
```
New utilities get their own folder under `Core`-style siblings (e.g. `Source/HelloNeighborUtilities/Public/<Feature>/`)
and their own subsystem/interface, so features stay independent of each other.
